#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Renderer/D3D11/CompiledShaders.hpp>

#include <projectM-4/projectM.h>

#include <gtest/gtest.h>

#include <windows.h>

#include <atomic>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using libprojectM::Renderer::CompiledShaders;

class CompiledShadersTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Includes characters that aren't in any code page together.
        wchar_t temporaryFolder[MAX_PATH + 1]{};
        GetTempPathW(MAX_PATH + 1, temporaryFolder);
        m_parent = std::wstring(temporaryFolder) + L"projectm_test_shaders_" + std::to_wstring(GetCurrentProcessId());
        m_folder = m_parent + L"\\\u05e9\u65e5";
    }

    void TearDown() override
    {
        for (auto const& name : Files(L"*"))
        {
            DeleteFileW((m_folder + L"\\" + name).c_str());
        }
        RemoveDirectoryW(m_folder.c_str());
        RemoveDirectoryW(m_parent.c_str());
    }

    static auto MakeCode(size_t size, uint8_t value) -> CompiledShaders::Code
    {
        return std::make_shared<const std::vector<uint8_t>>(size, value);
    }

    auto Files(const std::wstring& pattern) const -> std::vector<std::wstring>
    {
        std::vector<std::wstring> names;
        WIN32_FIND_DATAW data{};
        auto* const search = FindFirstFileW((m_folder + L"\\" + pattern).c_str(), &data);
        if (search != INVALID_HANDLE_VALUE)
        {
            do
            {
                if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
                {
                    names.emplace_back(data.cFileName);
                }
            } while (FindNextFileW(search, &data) != FALSE);
            FindClose(search);
        }
        return names;
    }

    /// Makes a file look as if it was used some days ago.
    void SetAge(const CompiledShaders::Key& key, int days) const
    {
        FILETIME time{};
        GetSystemTimeAsFileTime(&time);
        auto const ticks = (static_cast<uint64_t>(time.dwHighDateTime) << 32 | time.dwLowDateTime) - days * 864000000000ULL;
        time.dwHighDateTime = static_cast<DWORD>(ticks >> 32);
        time.dwLowDateTime = static_cast<DWORD>(ticks);
        auto* const file = CreateFileW((m_folder + L"\\" + key.FileName()).c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        ASSERT_NE(file, INVALID_HANDLE_VALUE);
        SetFileTime(file, nullptr, nullptr, &time);
        CloseHandle(file);
    }

    std::wstring m_parent;
    std::wstring m_folder;
};

TEST_F(CompiledShadersTest, KeysAreDifferent)
{
    std::vector<CompiledShaders::Key> const keys{{"", ""}, {"a", ""}, {"", "a"}, {"a", "a"}, {"", std::string(1, '\0')}, {"", std::string(8, '\0')}, {"", std::string(16, '\0')}, {"", "12345678"}, {"", "123456781"}, {"1", "2345678"}};
    for (size_t left = 0; left < keys.size(); left++)
    {
        for (size_t right = 0; right < keys.size(); right++)
        {
            EXPECT_EQ(keys[left] < keys[right] || keys[right] < keys[left], left != right) << left << " " << right;
            EXPECT_EQ(keys[left].FileName() == keys[right].FileName(), left == right);
        }
    }
}

TEST_F(CompiledShadersTest, ForgetsTheOldestInMemory)
{
    CompiledShaders shaders(100);
    shaders.Insert({"", "1"}, MakeCode(40, 1));
    shaders.Insert({"", "2"}, MakeCode(40, 2));
    EXPECT_NE(shaders.Get({"", "1"}), nullptr);
    shaders.Insert({"", "3"}, MakeCode(40, 3));
    EXPECT_NE(shaders.Get({"", "1"}), nullptr);
    EXPECT_EQ(shaders.Get({"", "2"}), nullptr);
    ASSERT_NE(shaders.Get({"", "3"}), nullptr);
    EXPECT_EQ(*shaders.Get({"", "3"}), *MakeCode(40, 3));
}

TEST_F(CompiledShadersTest, SavesFiles)
{
    CompiledShaders shaders;
    shaders.Insert({"", "before"}, MakeCode(10, 1));
    ASSERT_TRUE(shaders.SetFolder(m_folder));
    shaders.Insert({"", "after"}, MakeCode(20, 2));
    EXPECT_EQ(Files(L"*").size(), 2u);

    CompiledShaders other;
    EXPECT_EQ(other.Get({"", "after"}), nullptr);
    ASSERT_TRUE(other.SetFolder(m_folder + L"/"));
    ASSERT_NE(other.Get({"", "before"}), nullptr);
    ASSERT_NE(other.Get({"", "after"}), nullptr);
    EXPECT_EQ(*other.Get({"", "before"}), *MakeCode(10, 1));
    EXPECT_EQ(*other.Get({"", "after"}), *MakeCode(20, 2));
    EXPECT_EQ(other.Get({"other", "after"}), nullptr);

    EXPECT_TRUE(other.SetFolder(L""));
    other.Insert({"", "without folder"}, MakeCode(20, 2));
    EXPECT_EQ(Files(L"*").size(), 2u);
}

TEST_F(CompiledShadersTest, IgnoresDamagedFiles)
{
    CompiledShaders::Key const key{"", "source"};
    {
        CompiledShaders shaders;
        ASSERT_TRUE(shaders.SetFolder(m_folder));
        shaders.Insert(key, MakeCode(100, 7));
    }
    auto const path = m_folder + L"\\" + key.FileName();
    std::ifstream input(path, std::ios::binary);
    std::string const original((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    input.close();
    ASSERT_GT(original.size(), 100u);

    auto const works = [&](const std::string& contents) {
        std::ofstream(path, std::ios::binary | std::ios::trunc).write(contents.data(), static_cast<std::streamsize>(contents.size()));
        CompiledShaders shaders;
        EXPECT_TRUE(shaders.SetFolder(m_folder));
        return shaders.Get(key) != nullptr;
    };
    EXPECT_TRUE(works(original));
    EXPECT_FALSE(works(""));
    EXPECT_FALSE(works(original + "x"));
    for (size_t position = 0; position < original.size(); position++)
    {
        auto damaged = original;
        damaged[position] = static_cast<char>(damaged[position] ^ 0x10);
        EXPECT_FALSE(works(damaged)) << position;
        EXPECT_FALSE(works(original.substr(0, position))) << position;
    }

    // A damaged file is replaced.
    CompiledShaders shaders;
    ASSERT_TRUE(shaders.SetFolder(m_folder));
    EXPECT_EQ(shaders.Get(key), nullptr);
    shaders.Insert(key, MakeCode(100, 7));
    CompiledShaders other;
    ASSERT_TRUE(other.SetFolder(m_folder));
    EXPECT_NE(other.Get(key), nullptr);
}

TEST_F(CompiledShadersTest, RemovesTheOldestFiles)
{
    CompiledShaders::Key const oldKey{"", "old"};
    CompiledShaders::Key const usedKey{"", "used"};
    CompiledShaders::Key const newKey{"", "new"};
    {
        CompiledShaders shaders;
        ASSERT_TRUE(shaders.SetFolder(m_folder));
        shaders.Insert(oldKey, MakeCode(1000, 1));
        shaders.Insert(usedKey, MakeCode(1000, 2));
        shaders.Insert(newKey, MakeCode(1000, 3));
    }
    std::ofstream(m_folder + L"\\other.txt") << std::string(5000, 'x');
    SetAge(oldKey, 10);
    SetAge(usedKey, 20);
    {
        // Reading a file counts as using it.
        CompiledShaders shaders;
        ASSERT_TRUE(shaders.SetFolder(m_folder));
        EXPECT_NE(shaders.Get(usedKey), nullptr);
    }

    CompiledShaders shaders(1000000, 3000);
    ASSERT_TRUE(shaders.SetFolder(m_folder));
    EXPECT_EQ(shaders.Get(oldKey), nullptr);
    EXPECT_NE(shaders.Get(usedKey), nullptr);
    EXPECT_NE(shaders.Get(newKey), nullptr);

    for (int index = 0; index < 20; index++)
    {
        shaders.Insert({"", std::to_string(index)}, MakeCode(1000, 4));
        EXPECT_LE(Files(L"*.pmshader").size(), 3u);
    }
    EXPECT_EQ(Files(L"other.txt").size(), 1u);
}

TEST_F(CompiledShadersTest, RefusesUnusableFolders)
{
    CreateDirectoryW(m_parent.c_str(), nullptr);
    CreateDirectoryW(m_folder.c_str(), nullptr);
    std::ofstream(m_folder + L"\\file") << "x";
    CompiledShaders shaders;
    EXPECT_FALSE(shaders.SetFolder(m_folder + L"\\file"));
    EXPECT_FALSE(shaders.SetFolder(L"?:\\<>"));

    // Still works without files.
    shaders.Insert({"", "1"}, MakeCode(10, 1));
    EXPECT_NE(shaders.Get({"", "1"}), nullptr);
}

TEST_F(CompiledShadersTest, CanBeUsedInSeveralThreads)
{
    // Two stores share a folder like two programs, and forget the shaders right away.
    CompiledShaders first(1);
    CompiledShaders second(1);
    ASSERT_TRUE(first.SetFolder(m_folder));
    ASSERT_TRUE(second.SetFolder(m_folder));

    std::atomic<int> errors{0};
    std::vector<std::thread> threads;
    for (int number = 0; number < 6; number++)
    {
        threads.emplace_back([&, number]() {
            auto& shaders = number % 2 == 0 ? first : second;
            for (int index = 0; index < 100; index++)
            {
                auto const value = static_cast<uint8_t>((index * 7 + number) % 10);
                CompiledShaders::Key const key{"", std::to_string(value)};
                auto const code = shaders.Get(key);
                if (!code)
                {
                    shaders.Insert(key, MakeCode(500u + value, value));
                }
                else if (*code != *MakeCode(500u + value, value))
                {
                    errors++;
                }
            }
        });
    }
    for (auto& thread : threads)
    {
        thread.join();
    }
    EXPECT_EQ(errors, 0);
    EXPECT_LE(Files(L"*.pmshader").size(), 10u);
}

TEST_F(CompiledShadersTest, FolderCanBeSetByTheApplication)
{
    std::string name(1000, '\0');
    name.resize(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, m_folder.data(), static_cast<int>(m_folder.size()),
                                                        &name[0], static_cast<int>(name.size()), nullptr, nullptr)));
    EXPECT_TRUE(projectm_d3d11_set_shader_cache_directory(name.c_str()));
    EXPECT_NE(GetFileAttributesW(m_folder.c_str()), INVALID_FILE_ATTRIBUTES);
    EXPECT_FALSE(projectm_d3d11_set_shader_cache_directory("?:\\<>"));
    EXPECT_TRUE(projectm_d3d11_set_shader_cache_directory(nullptr));
}
