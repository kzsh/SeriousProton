#include "graphics/opengl.h"

#include <logging.h>
#include <SDL_log.h>
#include <SDL_video.h>
#include <SDL_assert.h>

#include "stringImproved.h"

#include <cstring>

namespace sp {
	namespace gl {
		bool contextIsES = false;
	}
}

extern "C" {
    int SP_texture_compression_etc2 = 0;
    int SP_texture_compression_etc1 = 0;
    int SP_texture_compression_astc_ldr = 0;
    int SP_texture_compression_pvrtc = 0;
    int SP_texture_compression_pvrtc2 = 0;
    int SP_texture_compression_s3tc = 0;

    int SP_ANY_vertex_array_object = 0;
    void (APIENTRYP sp_glBindVertexArrayANY)(GLuint array) = nullptr;
    void (APIENTRYP sp_glDeleteVertexArraysANY)(GLsizei n, const GLuint* arrays) = nullptr;
    void (APIENTRYP sp_glGenVertexArraysANY)(GLsizei n, GLuint* arrays) = nullptr;
    GLboolean(APIENTRYP sp_glIsVertexArrayANY)(GLuint array) = nullptr;
}

#ifndef __EMSCRIPTEN__
namespace {

    const char* debugTypeLabel(GLenum type)
    {
        switch (type)
        {
        case GL_DEBUG_TYPE_ERROR:
            return "[Error] ";
        case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
            return "[Deprecated] ";
        case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
            return "[Undefined] ";
        case GL_DEBUG_TYPE_PORTABILITY:
            return "[Portability] ";
        case GL_DEBUG_TYPE_PERFORMANCE:
            return "[Performance] ";
        case GL_DEBUG_TYPE_OTHER:
            return "[Other] ";
        case GL_DEBUG_TYPE_MARKER:
            return "[Marker] ";
        default:
            return "[Unknown] ";
        }
    }

    const char* sourceLabel(GLenum source)
    {
        switch (source)
        {
            case GL_DEBUG_SOURCE_API:
                return "[API] ";
            case GL_DEBUG_SOURCE_WINDOW_SYSTEM:  
                return "[WindowSystem] ";
            case GL_DEBUG_SOURCE_SHADER_COMPILER:
                return "[ShaderCompiler] ";
            case GL_DEBUG_SOURCE_THIRD_PARTY:
                return "[ThirdParty] ";
            case GL_DEBUG_SOURCE_APPLICATION:
                return "[Application] ";
            case GL_DEBUG_SOURCE_OTHER:
                return "[Other] ";
            default:
                SDL_assert(false);
                return "[Unknown] ";
        }
    }
    ELogLevel severityCast(GLenum severity)
    {
        switch (severity)
        {
        case GL_DEBUG_SEVERITY_HIGH:
            return LOGLEVEL_ERROR;
        case GL_DEBUG_SEVERITY_MEDIUM:
            return LOGLEVEL_WARNING;
        case GL_DEBUG_SEVERITY_LOW:
            return LOGLEVEL_INFO;
        default:
            SDL_assert(false);
            [[fallthrough]];
        case GL_DEBUG_SEVERITY_NOTIFICATION:
            return LOGLEVEL_DEBUG;
        }
    }

    void APIENTRY debugCallback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* /*user*/)
    {
        Logging entry(severityCast(severity), __FILE__, __LINE__, "", "[GL] ", sourceLabel(source), debugTypeLabel(type), string(id) + " ", message);
    }
}
#endif//!__EMSCRIPTEN__


namespace sp {

void initOpenGL()
{
    static bool init_done = false;
    if (init_done)
        return;
    init_done = true;

    int major = 0, minor = 0;
    int profile_mask = 0;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile_mask);
    LOG(Info, "OpenGL context version: ", major, ".", minor, "(profile:", profile_mask, ")");
    
#ifdef __EMSCRIPTEN__
    // WebGL is always an ES context, and every entry point is linked in statically.
    gl::contextIsES = true;
#else
    gl::contextIsES = profile_mask == SDL_GL_CONTEXT_PROFILE_ES;
    if (gl::contextIsES)
    {
        if (!gladLoadGLES2Loader(&SDL_GL_GetProcAddress)) {
            LOG(Error, "Failed to initialize OpenGL functions...");
            exit(1);
        }
    }
    else
    {
        if (!gladLoadGLLoader(&SDL_GL_GetProcAddress)) {
            LOG(Error, "Failed to initialize OpenGL functions...");
            exit(1);
        }
    }
#endif

    // Find out supported compressed textures.
    GLint count{};
    glGetIntegerv(GL_NUM_COMPRESSED_TEXTURE_FORMATS, &count);
    std::vector<GLint> formats(count);
    glGetIntegerv(GL_COMPRESSED_TEXTURE_FORMATS, formats.data());
    SP_texture_compression_etc2 = std::find(std::begin(formats), std::end(formats), GL_COMPRESSED_RGBA8_ETC2_EAC) != std::end(formats);

#ifdef __EMSCRIPTEN__
    // No glad extension flags; ask the context directly. WebGL reports its own
    // extension names, so match on the distinctive part of each name.
    {
        const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
        auto has_extension = [extensions](const char* name) {
            return extensions && strstr(extensions, name) != nullptr;
        };
        SP_texture_compression_astc_ldr = has_extension("texture_compression_astc");
        SP_texture_compression_pvrtc2 = has_extension("pvrtc2");
        SP_texture_compression_pvrtc = has_extension("texture_compression_pvrtc");
        SP_texture_compression_s3tc = has_extension("texture_compression_s3tc");
        SP_texture_compression_etc1 = has_extension("ETC1_RGB8_texture") || has_extension("compressed_texture_etc1");
    }
#else
    SP_texture_compression_astc_ldr = GLAD_GL_KHR_texture_compression_astc_ldr;
    SP_texture_compression_pvrtc2 = GLAD_GL_IMG_texture_compression_pvrtc2;
    SP_texture_compression_pvrtc = GLAD_GL_IMG_texture_compression_pvrtc;
    SP_texture_compression_s3tc = GLAD_GL_EXT_texture_compression_s3tc;
    SP_texture_compression_etc1 = GLAD_GL_OES_compressed_ETC1_RGB8_texture;
#endif

    
    // Setup VAO functions.
#ifdef __EMSCRIPTEN__
    // WebGL1 exposes VAOs through OES_vertex_array_object, which emscripten
    // always provides (emulating it on top of WebGL2 when needed).
    sp_glBindVertexArrayANY = glBindVertexArrayOES;
    sp_glDeleteVertexArraysANY = glDeleteVertexArraysOES;
    sp_glGenVertexArraysANY = glGenVertexArraysOES;
    sp_glIsVertexArrayANY = glIsVertexArrayOES;
    SP_ANY_vertex_array_object = 1;
#else
    if (GLAD_GL_ARB_vertex_array_object)
    {
        sp_glBindVertexArrayANY = glad_glBindVertexArray;
        sp_glDeleteVertexArraysANY = glad_glDeleteVertexArrays;
        sp_glGenVertexArraysANY = glad_glGenVertexArrays;
        sp_glIsVertexArrayANY = glad_glIsVertexArray;
    }
    else if(GLAD_GL_OES_vertex_array_object)
    {
        sp_glBindVertexArrayANY = glad_glBindVertexArrayOES;
        sp_glDeleteVertexArraysANY = glad_glDeleteVertexArraysOES;
        sp_glGenVertexArraysANY = glad_glGenVertexArraysOES;
        sp_glIsVertexArrayANY = glad_glIsVertexArrayOES;
    }
    else if (GLAD_GL_APPLE_vertex_array_object)
    {
        sp_glBindVertexArrayANY = glad_glBindVertexArrayAPPLE;
        sp_glDeleteVertexArraysANY = glad_glDeleteVertexArraysAPPLE;
        sp_glGenVertexArraysANY = glad_glGenVertexArraysAPPLE;
        sp_glIsVertexArrayANY = glad_glIsVertexArrayAPPLE;
    }

    if (GLAD_GL_ARB_vertex_array_object || GLAD_GL_OES_vertex_array_object || GLAD_GL_APPLE_vertex_array_object)
    {
        SP_ANY_vertex_array_object = 1;
    }
#endif

    SDL_assert_always(glGetError() == GL_NO_ERROR);
}

namespace gl {
    bool enableDebugOutput(bool synchronous)
    {
#ifdef __EMSCRIPTEN__
        // WebGL has no KHR_debug equivalent.
        (void)synchronous;
        return false;
#else
        if (GLAD_GL_KHR_debug)
        {
            glDebugMessageCallback(debugCallback, nullptr);
            glDebugMessageControl(
                GL_DONT_CARE /* any source */,
                GL_DONT_CARE /* any type */,
                GL_DEBUG_SEVERITY_HIGH, 0, nullptr, GL_TRUE);
            glEnable(synchronous ? GL_DEBUG_OUTPUT_SYNCHRONOUS : GL_DEBUG_OUTPUT);
            return true;
        }

        return false;
#endif
    }
}

#ifdef SP_ENABLE_OPENGL_TRACING
    namespace details {
        //#define FULL_LOG
        void traceOpenGLCall(const char* function_name, const char* source_file, const char* source_function, int source_line_number, const string& parameters)
        {
            int error = glad_glGetError();
    #ifdef FULL_LOG
    #if defined(ANDROID) || defined(__EMSCRIPTEN__)
            LOG(Debug, "GL_TRACE", source_file, source_line_number, source_function, function_name, parameters);
            if (error)
                LOG(Error, "GL_TRACE ERROR", error);
    #else
            static FILE* f = nullptr;
            if (!f)
                f = fopen("opengl.trace.txt", "wt");
            fprintf(f, "%80s:%4d %60s %s %s\n", source_file, source_line_number, source_function, function_name, parameters.c_str());
            if (error)
                fprintf(f, "ERROR: %d\n", error);
    #endif
    #else
            SDL_assert_always(error == GL_NO_ERROR);
            if (error != GL_NO_ERROR)
            {
                LOG(Error, "glGetError:", error, "@", source_file, ":", source_line_number, ":", source_function, ":", function_name, ":", parameters);
            }

    #endif
        }
    }
#endif//SP_ENABLE_OPENGL_TRACING
}//namespace sp