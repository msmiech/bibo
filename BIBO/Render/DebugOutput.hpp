#ifndef BIBO_RENDER_DEBUGOUTPUT_HPP_
#define BIBO_RENDER_DEBUGOUTPUT_HPP_

namespace bibo {
namespace render {
/**
 * Prints the errors and warnings of the driver, right where they happen. Needs
 * a debug context (GLFW_OPENGL_DEBUG_CONTEXT), which can slow down the driver:
 * the game only asks for one in debug builds.
 */
void EnableDebugOutput();
}  // namespace render
}  // namespace bibo

#endif  // BIBO_RENDER_DEBUGOUTPUT_HPP_
