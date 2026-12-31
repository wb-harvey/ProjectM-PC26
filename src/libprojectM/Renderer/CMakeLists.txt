set(TRANSITION_SHADER_FILES
        TransitionShaders/TransitionShaderBuiltInCircleGlsl330.frag
        TransitionShaders/TransitionShaderBuiltInPlasmaGlsl330.frag
        TransitionShaders/TransitionShaderBuiltInSimpleBlendGlsl330.frag
        TransitionShaders/TransitionShaderBuiltInSweepGlsl330.frag
        TransitionShaders/TransitionShaderBuiltInWarpGlsl330.frag
        TransitionShaders/TransitionShaderBuiltInZoomBlurGlsl330.frag
        TransitionShaders/TransitionVertexShaderGlsl330.vert
        TransitionShaders/TransitionShaderHeaderGlsl330.frag
        TransitionShaders/TransitionShaderMainGlsl330.frag

        # The same shaders for Direct3D 11
        TransitionShaders/TransitionShaderBuiltInCircleHlsl50.frag
        TransitionShaders/TransitionShaderBuiltInPlasmaHlsl50.frag
        TransitionShaders/TransitionShaderBuiltInSimpleBlendHlsl50.frag
        TransitionShaders/TransitionShaderBuiltInSweepHlsl50.frag
        TransitionShaders/TransitionShaderBuiltInWarpHlsl50.frag
        TransitionShaders/TransitionShaderBuiltInZoomBlurHlsl50.frag
        TransitionShaders/TransitionVertexShaderHlsl50.vert
        TransitionShaders/TransitionShaderHeaderHlsl50.frag
        TransitionShaders/TransitionShaderMainHlsl50.frag
        )

include(GenerateShaderResources)
generate_shader_resources(${CMAKE_CURRENT_BINARY_DIR}/BuiltInTransitionsResources.hpp
        ${TRANSITION_SHADER_FILES}
        )

add_library(Renderer OBJECT
        ${CMAKE_CURRENT_BINARY_DIR}/BuiltInTransitionsResources.hpp
        BlendMode.cpp
        BlendMode.hpp
        Color.hpp
        ColorFormat.hpp
        CopyTexture.cpp
        CopyTexture.hpp
        FileScanner.cpp
        FileScanner.hpp
        Framebuffer.cpp
        Framebuffer.hpp
        Graphics.cpp
        Graphics.hpp
        GraphicsDevice.cpp
        GraphicsDevice.hpp
        IdleTextures.hpp
        Mesh.cpp
        Mesh.hpp
        MilkdropNoise.cpp
        MilkdropNoise.hpp
        OpenGL/OpenGL.h
        OpenGL/OpenGLGraphics.cpp
        OpenGL/OpenGLGraphics.hpp
        Platform/DynamicLibrary.cpp
        Platform/DynamicLibrary.hpp
        Platform/GladLoader.cpp
        Platform/GladLoader.hpp
        Platform/GLProbe.cpp
        Platform/GLProbe.hpp
        Platform/GLResolver.cpp
        Platform/GLResolver.hpp
        Point.hpp
        PresetTransition.cpp
        PresetTransition.hpp
        RenderContext.hpp
        RendererSelector.cpp
        RendererSelector.hpp
        Sampler.cpp
        Sampler.hpp
        Shader.cpp
        Shader.hpp
        ShaderCache.cpp
        ShaderCache.hpp
        Texture.cpp
        Texture.hpp
        TextureAttachment.cpp
        TextureAttachment.hpp
        TextureManager.cpp
        TextureManager.hpp
        TextureSamplerDescriptor.cpp
        TextureSamplerDescriptor.hpp
        TextureUV.hpp
        TouchRenderer.cpp
        TouchRenderer.hpp
        TransitionShaderManager.cpp
        TransitionShaderManager.hpp
        VertexArray.hpp
        VertexBuffer.hpp
        VertexBufferUsage.hpp
        VertexIndexArray.cpp
        VertexIndexArray.hpp
        Platform/DynamicLibrary_win32.cpp
        Platform/DynamicLibrary_uwp.cpp
        Platform/DynamicLibrary_posix.cpp
        Platform/DynamicLibrary_emscripten.cpp
        Platform/PlatformLibraryNames.hpp
)

if(ENABLE_D3D11)
    target_sources(Renderer
            PRIVATE
            D3D11/CompiledShaders.cpp
            D3D11/CompiledShaders.hpp
            D3D11/D3D11Device.cpp
            D3D11/D3D11Device.hpp
            D3D11/D3D11Graphics.cpp
            D3D11/D3D11Graphics.hpp
            )

    # The OpenGL fallback for windows. OpenGL ES contexts would need another library.
    if(NOT ENABLE_GLES)
        target_sources(Renderer
                PRIVATE
                OpenGL/OpenGLWindow.cpp
                OpenGL/OpenGLWindow.hpp
                )
    endif()
endif()

target_include_directories(Renderer
        PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/.."
        "${CMAKE_CURRENT_BINARY_DIR}"
        PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}"
        )

target_link_libraries(Renderer
        PRIVATE
        libprojectM::API # For export header
        PUBLIC
        glm::glm
        hlslparser
        stb_image
        glad
        ${PROJECTM_OPENGL_LIBRARIES}
        )

if(PROJECTM_FILESYSTEM_USE_BOOST)
    target_link_libraries(Renderer
        PRIVATE
        ${PROJECTM_FILESYSTEM_LIBRARY}
    )
endif()

set_target_properties(Renderer PROPERTIES
        FOLDER libprojectM
        )

if(BUILD_SHARED_LIBS)
    if(ENABLE_CXX_INTERFACE)
        target_compile_definitions(Renderer
                PRIVATE
                projectM_api_EXPORTS
                )
    else()
        target_compile_definitions(Renderer
                PRIVATE
                PROJECTM_CXX_STATIC_DEFINE
                )
    endif()
else()
    target_compile_definitions(Renderer
            PRIVATE
            PROJECTM_STATIC_DEFINE
            PROJECTM_CXX_STATIC_DEFINE
            )
endif()
