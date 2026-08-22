#ifndef SP_GRAPHICS_OPENGL_H
#define SP_GRAPHICS_OPENGL_H

#ifdef __EMSCRIPTEN__
// Emscripten provides the GLES2 entry points directly (mapped onto WebGL), there is
// nothing to load at runtime, so glad is not used there.
#define GL_GLEXT_PROTOTYPES
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#ifndef APIENTRY
#define APIENTRY GL_APIENTRY
#endif
#ifndef APIENTRYP
#define APIENTRYP GL_APIENTRY *
#endif
#ifndef GLAPI
#define GLAPI extern
#endif
// Packed depth/stencil is an extension in GLES2/WebGL1, with the same values.
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 GL_DEPTH24_STENCIL8_OES
#endif
#ifndef GL_DEPTH_STENCIL_ATTACHMENT
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#endif
#else
#include <glad/glad.h>
#endif

extern "C" {
	// Compressed texture format support. On ES/WebGL these have to be checked at runtime.
	GLAPI int SP_texture_compression_etc2;
	GLAPI int SP_texture_compression_etc1;
	GLAPI int SP_texture_compression_astc_ldr;
	GLAPI int SP_texture_compression_pvrtc;
	GLAPI int SP_texture_compression_pvrtc2;
	GLAPI int SP_texture_compression_s3tc;

#ifndef GL_COMPRESSED_RGBA8_ETC2_EAC
#define GL_COMPRESSED_RGBA8_ETC2_EAC 0x9278
#endif

	// VAO functions come in a lot of flavors (APPLE, ARB, OES)
	// but they all have the same prototype.
	// Masquerade them to avoid callers to have to constantly check which extension is active
	// To pick the right one.
	GLAPI int SP_ANY_vertex_array_object;
	GLAPI void (APIENTRYP sp_glBindVertexArrayANY)(GLuint);
	GLAPI void (APIENTRYP sp_glDeleteVertexArraysANY)(GLsizei n, const GLuint* arrays);
	GLAPI void (APIENTRYP sp_glGenVertexArraysANY)(GLsizei n, GLuint* arrays);
	GLAPI GLboolean (APIENTRYP sp_glIsVertexArrayANY)(GLuint array);
}

namespace sp {
	void initOpenGL();

	namespace gl {
		bool enableDebugOutput(bool synchronous);
		extern bool contextIsES;

		// glClearDepth is desktop-only, ES/WebGL only has the float variant.
		inline void clearDepth(float depth)
		{
#ifdef __EMSCRIPTEN__
			glClearDepthf(depth);
#else
			if (contextIsES)
				glClearDepthf(depth);
			else
				glClearDepth(static_cast<double>(depth));
#endif
		}
	}
}//namespace sp


// Tracing is driven by glDebug.inl, which is generated from glad's header,
// so it is unavailable on the glad-less emscripten build.
#if defined(DEBUG) && !defined(__EMSCRIPTEN__)
#define SP_ENABLE_OPENGL_TRACING
#endif


#ifdef SP_ENABLE_OPENGL_TRACING
#include <type_traits>
#include <functional>

#include <SDL_assert.h>
#include <stringImproved.h>

namespace sp {
	namespace details {
		void traceOpenGLCall(const char* function_name, const char* source_file, const char* source_function, int source_line_number, const string& parameters);
		static inline string traceOpenGLCallParams() { return ""; }
		template<typename T> std::enable_if_t<std::is_integral_v<T>, string> traceOpenGLCallParam(T n) { return string(static_cast<int>(n)); }
		template<typename T> std::enable_if_t<std::is_floating_point_v<T>, string> traceOpenGLCallParam(T n) { return string(static_cast<float>(n)); }
		template<typename T> std::enable_if_t<std::is_pointer_v<T>, string> traceOpenGLCallParam(T) { return "[ptr]"; }
		template<typename T> std::enable_if_t<std::is_null_pointer_v<T>, string> traceOpenGLCallParam(T) { return "[null]"; }
		template<typename A1> string traceOpenGLCallParams(A1&& a) { return traceOpenGLCallParam(std::forward<A1>(a)); }
		template<typename A1, typename... ARGS> string traceOpenGLCallParams(A1&& a, ARGS&&... args) { return traceOpenGLCallParam(std::forward<A1>(a)) + ", " + traceOpenGLCallParams(std::forward<ARGS>(args)...); }
	}

	template<typename F, typename... ARGS>
	auto glWrapper(const char* function_name, const char* source_file, const char* source_function, int source_line_number, const string& parameters, F&& function, ARGS&&... args)
	{
		static_assert(std::is_pointer_v<std::remove_reference_t<F>>, "Expects function to be a C function pointer!");
		SDL_assert_always(function != nullptr);
		if constexpr (!std::is_void_v<std::invoke_result_t<F, ARGS...>>)
		{
			auto result = std::invoke(std::forward<F>(function), std::forward<ARGS>(args)...);
			details::traceOpenGLCall(function_name, source_file, source_function, source_line_number, parameters);
			return result;
		}
		else
		{
			std::invoke(std::forward<F>(function), std::forward<ARGS>(args)...);
			details::traceOpenGLCall(function_name, source_file, source_function, source_line_number, parameters);
		}
	}

}//namespace sp

#ifdef _MSC_VER
#define SP_PRETTY_FUNCTION __FUNCTION__
#else
#define SP_PRETTY_FUNCTION __PRETTY_FUNCTION__
#endif

#define SP_TRACE_OPENGL_CALL(name, function, ...) sp::glWrapper(name, __FILE__, SP_PRETTY_FUNCTION, __LINE__, sp::details::traceOpenGLCallParams(__VA_ARGS__), function,##__VA_ARGS__)

#include "graphics/glDebug.inl"

#define glBindVertexArrayANY(...) SP_TRACE_OPENGL_CALL("glBindVertexArrayANY", sp_glBindVertexArrayANY,##__VA_ARGS__)
#define glDeleteVertexArraysANY(...) SP_TRACE_OPENGL_CALL("glDeleteVertexArraysANY", sp_glDeleteVertexArraysANY,##__VA_ARGS__)
#define glGenVertexArraysANY(...) SP_TRACE_OPENGL_CALL("glGenVertexArraysANY", sp_glGenVertexArraysANY,##__VA_ARGS__)
#define glIsVertexArrayANY(...) SP_TRACE_OPENGL_CALL("glIsVertexArrayANY", sp_glIsVertexArrayANY,##__VA_ARGS__)
#else // SP_ENABLE_OPENGL_TRACING
#define glBindVertexArrayANY sp_glBindVertexArrayANY
#define glDeleteVertexArraysANY sp_glDeleteVertexArraysANY
#define glGenVertexArraysANY sp_glGenVertexArraysANY
#define glIsVertexArrayANY sp_glIsVertexArrayANY
#endif // SP_ENABLE_OPENGL_TRACING
#endif//SP_GRAPHICS_OPENGL_H
