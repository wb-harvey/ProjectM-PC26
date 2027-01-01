/**
 * @file PresetState.hpp
 *
 * Declares a class that hold the variable states for a single preset.
 */
#pragma once

#include "Constants.hpp"

#include "AudioVariables.hpp"
#include "BlurTexture.hpp"
#include "EquationCode.hpp"
#include "SpectrumTexture.hpp"
#include "SystemClock.hpp"
#include "WaveTexture.hpp"

#include <Audio/FrameAudioData.hpp>

#include <Renderer/RenderContext.hpp>
#include <Renderer/Shader.hpp>
#include <Renderer/TextureSamplerDescriptor.hpp>

#include <projectm-eval.h>

#include <array>
#include <memory>
#include <string>

namespace libprojectM {
namespace MilkdropPreset {

class PresetFileParser;

using BlendableFloat = float; //!< Currently a placeholder to mark blendable values.

/**
 * @brief Hold the current preset state and initial values.
 *
 * This is the base state class which is filled on preset load and updated between frames
 * to reflect the current state of rendering.
 */
class PresetState
{
public:
    PresetState();

    ~PresetState();

    /**
     * @brief Loads the initial values and code from the preset file.
     * @param parsedFile The file parser with the preset data.
     */
    void Initialize(PresetFileParser& parsedFile);

    /**
     * @brief Loads or compiles the generic shaders.
     * Call after setting renderContext.
     */
    void LoadShaders();

    BlendableFloat gammaAdj{2.0f};
    BlendableFloat videoEchoZoom{2.0f};
    BlendableFloat videoEchoAlpha{0.0f};
    BlendableFloat videoEchoAlphaOld{0.0f};
    int videoEchoOrientation{0};
    int videoEchoOrientationOld{0};

    BlendableFloat decay{0.98f};

    int waveMode{0};
    int oldWaveMode{-1};
    bool additiveWaves{false};
    BlendableFloat waveAlpha{0.8f};
    BlendableFloat waveScale{1.0f};
    BlendableFloat waveSmoothing{0.75f};
    bool waveDots{false};
    bool waveThick{false};
    float waveThickness{0.0f}; //!< Width of a smooth line in pixels, MilkDrop 3 only. 0 draws the classic line.
    BlendableFloat waveParam{0.0f};
    bool modWaveAlphaByvolume{false};
    BlendableFloat modWaveAlphaStart{0.75f};
    BlendableFloat modWaveAlphaEnd{0.95f};
    float warpAnimSpeed{1.0f};
    BlendableFloat warpScale{1.0f};
    BlendableFloat zoomExponent{1.0f};
    BlendableFloat shader{0.0f};
    bool maximizeWaveColor{true};
    bool texWrap{true};
    bool darkenCenter{false};
    bool redBlueStereo{false};
    bool brighten{false};
    bool darken{false};
    bool solarize{false};
    bool invert{false};

    BlendableFloat zoom{1.0f};
    BlendableFloat rot{0.0f};
    BlendableFloat rotCX{0.5f};
    BlendableFloat rotCY{0.5f};
    BlendableFloat xPush{0.0f};
    BlendableFloat yPush{0.0f};
    BlendableFloat warpAmount{1.0f};
    BlendableFloat stretchX{1.0f};
    BlendableFloat stretchY{1.0f};
    BlendableFloat waveR{1.0f};
    BlendableFloat waveG{1.0f};
    BlendableFloat waveB{1.0f};
    BlendableFloat waveX{0.5f};
    BlendableFloat waveY{0.5f};
    BlendableFloat outerBorderSize{0.01f};
    BlendableFloat outerBorderR{0.0f};
    BlendableFloat outerBorderG{0.0f};
    BlendableFloat outerBorderB{0.0f};
    BlendableFloat outerBorderA{0.0f};
    BlendableFloat innerBorderSize{0.01f};
    BlendableFloat innerBorderR{0.25f};
    BlendableFloat innerBorderG{0.25f};
    BlendableFloat innerBorderB{0.25f};
    BlendableFloat innerBorderA{0.0f};
    BlendableFloat mvX{12.0f};
    BlendableFloat mvY{9.0f};
    BlendableFloat mvDX{0.0f};
    BlendableFloat mvDY{0.0f};
    BlendableFloat mvL{0.9f};
    BlendableFloat mvR{1.0f};
    BlendableFloat mvG{1.0f};
    BlendableFloat mvB{1.0f};
    BlendableFloat mvA{0.0f};
    BlendableFloat blur1Min{0.0f};
    BlendableFloat blur2Min{0.0f};
    BlendableFloat blur3Min{0.0f};
    BlendableFloat blur1Max{1.0f};
    BlendableFloat blur2Max{1.0f};
    BlendableFloat blur3Max{1.0f};
    BlendableFloat blur1EdgeDarken{0.25f};
    float fftAttack{0.5f}; //!< How fast rising bars of the spectrum are followed in get_fft(), MilkDrop 3 only.
    float fftDecay{0.7f};  //!< How slowly bars of the spectrum fall in get_fft(), MilkDrop 3 only.
    float fftPeak{0.5f};       //!< How fast the peaks fall in get_fft_peak(), MilkDrop 3 only.
    float fftPeakHold{0.75f};  //!< How long a peak stays before it falls, in seconds, MilkDrop 3 only.

    int presetVersion{100};        //!< Value of MILKDROP_PRESET_VERSION in preset files.
    int warpShaderVersion{2};      //!< PSVERSION or PSVERSION_WARP.
    int compositeShaderVersion{2}; //!< PSVERSION or PSVERSION_COMP.

    std::array<float, 4> hueRandomOffsets{}; //!< Constant offsets for the hue animation. MilkDrop never sets its own, so they are always 0.

    projectm_eval_mem_buffer globalMemory{nullptr};  //!< gmegabuf data. Using per-frame buffers in projectM to reduce interference.
    double globalRegisters[100]{};                   //!< Global reg00-reg99 variables.
    std::array<double, QVarCount> frameQVariables{}; //!< Q variables after per-frame code evaluation.

    libprojectM::Audio::FrameAudioData audioData; //!< Holds audio/spectrum data and values for beat detection.
    Renderer::RenderContext renderContext;        //!< Current renderer state data like viewport size and generic shaders.

    EquationCode perFrameInitCode; //!< Preset init code, run once on load.
    EquationCode perFrameCode;    //!< Preset per-frame code, run once at the start of each frame.
    EquationCode perPixelCode;    //!< Preset per-pixel/per-vertex code, run once per warp mesh vertex.

    std::array<EquationCode, CustomWaveformCount> customWaveInitCode;    //!< Custom wave init code, run once on load.
    std::array<EquationCode, CustomWaveformCount> customWavePerFrameCode; //!< Custom wave per-frame code, run once after the per-frame code.
    std::array<EquationCode, CustomWaveformCount> customWavePerPointCode; //!< Custom wave per-point code, run once per waveform vertex.

    std::array<EquationCode, CustomShapeCount> customShapeInitCode;    //!< Custom shape init code, run once on load.
    std::array<EquationCode, CustomShapeCount> customShapePerFrameCode; //!< Custom shape per-frame code, run once per shape instance.

    AudioVariables::Names ownAudioNames; //!< Names of the audio variables which the preset uses for its own values.

    std::string warpShader;      //!< Warp shader code.
    std::string compositeShader; //!< Composite shader code.
    std::string commonShader;    //!< Code shared by the buffers and shaders with a mainImage() function, a feature of .milk3 presets.

    /**
     * @brief An additional image drawn before the warp shader.
     */
    struct Buffer {
        std::string code;                           //!< The shader code. The buffer isn't used if empty.
        int format{16};                             //!< Bits per color channel, 16 or 32.
        bool mipmap{false};                         //!< true if smaller copies of the image are created in every frame.
        float scale{1.0f};                          //!< Size relative to the main image, 0.125 to 4.
        std::shared_ptr<Renderer::Texture> texture; //!< The image drawn last.
    };
    std::array<Buffer, BufferCount> buffers; //!< The buffers A to D.

    /**
     * @brief The values of shaders in the style of Shadertoy.
     */
    struct ShadertoyValues {
        bool started{false};          //!< true if the first frame was drawn.
        float lastTime{0.0f};         //!< Time of the last frame in the render context.
        float time{0.0f};             //!< Seconds since the first frame.
        float delta{0.0f};            //!< Duration of the last frame in seconds.
        int frame{-1};                //!< Frame number, starting with 0.
        bool mouseDown{false};        //!< true if the mouse button was down in the last frame.
        std::array<float, 4> mouse{}; //!< Last position while the button was down, and the position of the click.
        std::array<float, 4> date{};  //!< Year, month, day and seconds.
    };
    ShadertoyValues shadertoy; //!< The values for the current frame.

    SystemClock clock; //!< Local date and time of the current frame.

    std::weak_ptr<Renderer::Shader> untexturedShader; //!< Shader used to draw untextured primitives, e.g. waveforms.
    std::weak_ptr<Renderer::Shader> texturedShader;   //!< Shader used to draw textured primitives, e.g. textured shapes and the warp mesh.

    std::weak_ptr<Renderer::Texture> mainTexture; //!< A weak reference to the main texture in the preset framebuffer.
    BlurTexture blurTexture;                      //!< The blur textures used in this preset. Contents depend on the shader code using GetBlurX().
    SpectrumTexture spectrumTexture;              //!< The audio spectrum, only used by shaders with get_fft().
    WaveTexture waveTexture;                      //!< The audio waveform, only used by shaders with get_wave().

    std::map<int, Renderer::TextureSamplerDescriptor> randomTextureDescriptors; //!< Descriptors for random texture IDs. Should be the same across both warp and comp shaders.

    static const glm::mat4 orthogonalProjection;        //!< Projection matrix that transforms DirectX screen-space coordinates into the OpenGL coordinate frame.
    static const glm::mat4 orthogonalProjectionFlipped; //!< Projection matrix that transforms DirectX screen-space coordinates into the OpenGL coordinate frame.

    /**
     * @brief Returns a black image, used for the webcam and buffers without code.
     */
    auto BlackTexture() -> std::shared_ptr<Renderer::Texture>;

    /**
     * @brief Updates the textures with audio data for the current frame.
     */
    void UpdateAudioTextures();

    /**
     * @brief Updates the pixel-aligned projection matrices for the current viewport size.
     *
     * Direct3D 9 has its pixel centers on whole coordinates, OpenGL between them. Everything Milkdrop draws into
     * the main image thus appears half a pixel further to the right and bottom than the same coordinates in OpenGL.
     * As this image is fed back into the next frame, the difference adds up and changes the look of many presets.
     */
    void UpdatePixelAlignedProjections();

    /**
     * @brief Returns the translation which moves drawings to the Direct3D 9 pixel centers.
     * @param viewportWidth The width of the image in pixels.
     * @param viewportHeight The height of the image in pixels.
     */
    static auto PixelAlignment(int viewportWidth, int viewportHeight) -> glm::mat4;

    glm::mat4 pixelAlignedProjection{1.0f};        //!< Same as orthogonalProjection, but with Direct3D 9 pixel alignment.
    glm::mat4 pixelAlignedProjectionFlipped{1.0f}; //!< Same as orthogonalProjectionFlipped, but with Direct3D 9 pixel alignment.

private:
    std::shared_ptr<Renderer::Texture> m_blackTexture; //!< A single black pixel, created on first use.
};

} // namespace MilkdropPreset
} // namespace libprojectM
