#include "DebugOutput.hpp"

#include <GL/glew.h>

#include <iostream>

namespace bibo::render {

namespace {
const char* DebugSourceName(GLenum source) {
  switch (source) {
    case GL_DEBUG_SOURCE_API:
      return "API";
    case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
      return "Window System";
    case GL_DEBUG_SOURCE_SHADER_COMPILER:
      return "Shader Compiler";
    case GL_DEBUG_SOURCE_THIRD_PARTY:
      return "Third Party";
    case GL_DEBUG_SOURCE_APPLICATION:
      return "Application";
    default:
      return "Other";
  }
}

const char* DebugTypeName(GLenum type) {
  switch (type) {
    case GL_DEBUG_TYPE_ERROR:
      return "Error";
    case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
      return "Deprecated Behavior";
    case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
      return "Undefined Behavior";
    case GL_DEBUG_TYPE_PORTABILITY:
      return "Portability";
    case GL_DEBUG_TYPE_PERFORMANCE:
      return "Performance";
    default:
      return "Other";
  }
}

const char* DebugSeverityName(GLenum severity) {
  switch (severity) {
    case GL_DEBUG_SEVERITY_HIGH:
      return "High";
    case GL_DEBUG_SEVERITY_MEDIUM:
      return "Medium";
    case GL_DEBUG_SEVERITY_LOW:
      return "Low";
    default:
      return "Unknown";
  }
}

void GLAPIENTRY DebugCallback(GLenum source, GLenum type, GLuint id,
                              GLenum severity, GLsizei, const GLchar* message,
                              const void*) {
  // Notifications come e.g. where the driver keeps a buffer, for every chunk of
  // the streamed world
  if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
    return;
  }
  std::cout << "OpenGL DEBUG: " << message
            << " [Source = " << DebugSourceName(source)
            << ", Type = " << DebugTypeName(type)
            << ", Severity = " << DebugSeverityName(severity) << ", ID = " << id
            << "]" << std::endl;
}
}  // namespace

void EnableDebugOutput() {
  // Core in OpenGL 4.3, which the game needs. Synchronous: the callback runs
  // right where the error happens.
  if (glDebugMessageCallback != nullptr) {
    glDebugMessageCallback(DebugCallback, nullptr);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
  }
}

}  // namespace bibo::render
