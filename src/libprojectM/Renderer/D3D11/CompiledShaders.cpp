#include "Renderer/D3D11/CompiledShaders.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <cwchar>

namespace libprojectM {
namespace Renderer {

namespace {

constexpr wchar_t fileExtension[] = L".pmshader";
constexpr size_t maximumCodeSize{16 * 1024 * 1024};

/// The start of each file. Files with any other content are ignored and replaced.
struct FileHeader {
    char magic[8]{'P', 'M', 'S', 'H', 'A', 'D', 'E', '1'};
    uint64_t keyFirst{};
    uint64_t keySecond{};
    uint64_t size{};
    uint64_t checksum{};
};

/**
 * @brief Calculates a 64 bit hash value.
 */
auto Hash(const void* data, size_t size, uint64_t value) -> uint64_t
{
    auto const* bytes = static_cast<const uint8_t*>(data);
    auto const mix = [&value](uint64_t block) {
        value ^= block;
        value *= 0x9e3779b97f4a7c15ULL;
        value ^= value >> 32;
        value *= 0xd6e8feb86659fd93ULL;
        value ^= value >> 29;
    };

    auto const length = static_cast<uint64_t>(size);
    for (; size >= sizeof(uint64_t); size -= sizeof(uint64_t), bytes += sizeof(uint64_t))
    {
        uint64_t block{};
        std::memcpy(&block, bytes, sizeof(block));
        mix(block);
    }
    uint64_t rest{};
    std::memcpy(&rest, bytes, size);
    mix(rest);
    mix(length);
    return value;
}

/// Closes a file at the end of a function.
class File
{
public:
    explicit File(HANDLE handle)
        : m_handle(handle)
    {
    }

    ~File()
    {
        Close();
    }

    File(const File&) = delete;
    auto operator=(const File&) -> File& = delete;

    auto IsOpen() const -> bool
    {
        return m_handle != INVALID_HANDLE_VALUE;
    }

    auto Handle() const -> HANDLE
    {
        return m_handle;
    }

    void Close()
    {
        if (IsOpen())
        {
            CloseHandle(m_handle);
            m_handle = INVALID_HANDLE_VALUE;
        }
    }

    auto Read(void* data, size_t size) const -> bool
    {
        DWORD count{};
        return ::ReadFile(m_handle, data, static_cast<DWORD>(size), &count, nullptr) != FALSE && count == size;
    }

    auto Write(const void* data, size_t size) const -> bool
    {
        DWORD count{};
        return ::WriteFile(m_handle, data, static_cast<DWORD>(size), &count, nullptr) != FALSE && count == size;
    }

private:
    HANDLE m_handle{INVALID_HANDLE_VALUE};
};

auto ToNumber(const FILETIME& time) -> uint64_t
{
    return static_cast<uint64_t>(time.dwHighDateTime) << 32 | time.dwLowDateTime;
}

/**
 * @brief Creates a folder and the ones it's in.
 */
void CreateFolders(const std::wstring& folder)
{
    for (size_t position = 0; (position = folder.find_first_of(L"\\/", position)) != std::wstring::npos; position++)
    {
        if (position > 0 && folder[position - 1] != L':')
        {
            CreateDirectoryW(folder.substr(0, position).c_str(), nullptr);
        }
    }
}

/**
 * @brief Returns the name of a new temporary file that's different for each thread and program.
 */
auto TemporaryName(const std::wstring& folder) -> std::wstring
{
    return folder + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetCurrentThreadId()) + L".tmp" + fileExtension;
}

} // namespace

CompiledShaders::Key::Key(const std::string& options, const std::string& source)
{
    first = Hash(source.data(), source.size(), Hash(options.data(), options.size(), 0x243f6a8885a308d3ULL));
    second = Hash(source.data(), source.size(), Hash(options.data(), options.size(), 0x13198a2e03707344ULL));
}

auto CompiledShaders::Key::FileName() const -> std::wstring
{
    wchar_t name[33];
    swprintf(name, 33, L"%016llx%016llx", static_cast<unsigned long long>(first), static_cast<unsigned long long>(second));
    return std::wstring(name) + fileExtension;
}

CompiledShaders::CompiledShaders(size_t memoryLimit, uint64_t folderLimit)
    : m_memoryLimit(memoryLimit)
    , m_folderLimit(folderLimit)
{
}

auto CompiledShaders::Shared() -> CompiledShaders&
{
    static CompiledShaders shaders;
    return shaders;
}

auto CompiledShaders::SetFolder(std::wstring folder) -> bool
{
    std::lock_guard<std::mutex> const lock(m_mutex);

    m_folder.clear();
    m_folderSize = 0;
    if (folder.empty())
    {
        return true;
    }

    if (folder.back() != L'\\' && folder.back() != L'/')
    {
        folder += L'\\';
    }
    CreateFolders(folder);

    auto const testName = TemporaryName(folder);
    {
        File const test(CreateFileW(testName.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr));
        if (!test.IsOpen())
        {
            return false;
        }
    }

    m_folder = std::move(folder);
    CleanFolder();

    // Shaders compiled before, e.g. for another instance.
    for (auto const& entry : m_entries)
    {
        if (GetFileAttributesW((m_folder + entry.first.FileName()).c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            WriteFile(entry.first, *entry.second);
        }
    }
    return true;
}

auto CompiledShaders::Get(const Key& key) -> Code
{
    std::lock_guard<std::mutex> const lock(m_mutex);

    auto const found = m_entriesByKey.find(key);
    if (found != m_entriesByKey.end())
    {
        m_entries.splice(m_entries.begin(), m_entries, found->second);
        return found->second->second;
    }

    if (m_folder.empty())
    {
        return {};
    }

    auto code = ReadFile(key);
    if (code)
    {
        InsertInMemory(key, code);
    }
    return code;
}

void CompiledShaders::Insert(const Key& key, const Code& code)
{
    std::lock_guard<std::mutex> const lock(m_mutex);

    if (m_entriesByKey.count(key) != 0)
    {
        return; // Another thread was faster.
    }

    InsertInMemory(key, code);
    if (!m_folder.empty())
    {
        WriteFile(key, *code);
    }
}

void CompiledShaders::InsertInMemory(const Key& key, const Code& code)
{
    m_entries.emplace_front(key, code);
    m_entriesByKey[key] = m_entries.begin();
    m_memorySize += code->size();

    while (m_memorySize > m_memoryLimit && m_entries.size() > 1)
    {
        m_memorySize -= m_entries.back().second->size();
        m_entriesByKey.erase(m_entries.back().first);
        m_entries.pop_back();
    }
}

auto CompiledShaders::ReadFile(const Key& key) const -> Code
{
    File const file(CreateFileW((m_folder + key.FileName()).c_str(), GENERIC_READ | FILE_WRITE_ATTRIBUTES,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr));
    FileHeader const expected;
    FileHeader header;
    LARGE_INTEGER fileSize{};
    if (!file.IsOpen() || !file.Read(&header, sizeof(header)) || GetFileSizeEx(file.Handle(), &fileSize) == FALSE ||
        std::memcmp(header.magic, expected.magic, sizeof(header.magic)) != 0 ||
        header.keyFirst != key.first || header.keySecond != key.second ||
        header.size == 0 || header.size > maximumCodeSize ||
        static_cast<uint64_t>(fileSize.QuadPart) != sizeof(header) + header.size)
    {
        return {};
    }

    auto code = std::make_shared<std::vector<uint8_t>>(static_cast<size_t>(header.size));
    if (!file.Read(code->data(), code->size()) || Hash(code->data(), code->size(), 0) != header.checksum)
    {
        return {};
    }

    // The date tells which files are still in use. Once a day is enough.
    FILETIME now{};
    FILETIME written{};
    GetSystemTimeAsFileTime(&now);
    constexpr uint64_t day{24ULL * 60 * 60 * 10000000};
    if (GetFileTime(file.Handle(), nullptr, nullptr, &written) != FALSE && ToNumber(now) > ToNumber(written) + day)
    {
        SetFileTime(file.Handle(), nullptr, nullptr, &now);
    }
    return code;
}

void CompiledShaders::WriteFile(const Key& key, const std::vector<uint8_t>& code)
{
    FileHeader header;
    header.keyFirst = key.first;
    header.keySecond = key.second;
    header.size = code.size();
    header.checksum = Hash(code.data(), code.size(), 0);

    // Other programs never see an incomplete file.
    auto const temporaryName = TemporaryName(m_folder);
    File file(CreateFileW(temporaryName.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file.IsOpen())
    {
        return;
    }
    bool const isComplete = file.Write(&header, sizeof(header)) && file.Write(code.data(), code.size());
    file.Close();
    if (!isComplete || MoveFileExW(temporaryName.c_str(), (m_folder + key.FileName()).c_str(), MOVEFILE_REPLACE_EXISTING) == FALSE)
    {
        DeleteFileW(temporaryName.c_str());
        return;
    }

    m_folderSize += sizeof(header) + code.size();
    if (m_folderSize > m_folderLimit)
    {
        CleanFolder();
    }
}

void CompiledShaders::CleanFolder()
{
    struct FoundFile {
        uint64_t time;
        uint64_t size;
        std::wstring name;
    };
    std::vector<FoundFile> files;

    WIN32_FIND_DATAW data{};
    auto* const search = FindFirstFileW((m_folder + L"*" + fileExtension).c_str(), &data);
    if (search == INVALID_HANDLE_VALUE)
    {
        m_folderSize = 0;
        return;
    }
    do
    {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        {
            files.push_back({ToNumber(data.ftLastWriteTime), static_cast<uint64_t>(data.nFileSizeHigh) << 32 | data.nFileSizeLow, data.cFileName});
        }
    } while (FindNextFileW(search, &data) != FALSE);
    FindClose(search);

    m_folderSize = 0;
    for (auto const& file : files)
    {
        m_folderSize += file.size;
    }
    if (m_folderSize <= m_folderLimit)
    {
        return;
    }

    // Leave some space, so this isn't needed again right away.
    std::sort(files.begin(), files.end(), [](const FoundFile& left, const FoundFile& right) {
        return left.time < right.time;
    });
    for (auto const& file : files)
    {
        if (m_folderSize <= m_folderLimit / 4 * 3)
        {
            break;
        }
        if (DeleteFileW((m_folder + file.name).c_str()) != FALSE)
        {
            m_folderSize -= file.size;
        }
    }
}

} // namespace Renderer
} // namespace libprojectM
