#ifndef BIBO_RENDER_TEXTRENDERER_HPP_
#define BIBO_RENDER_TEXTRENDERER_HPP_
#include <GL/glew.h>

#include <glm/glm.hpp>
#include <map>
#include <string>

#include "../Resources/Shader.hpp"
#include "GlObject.hpp"

namespace bibo {
namespace render {
/**
 * Draws lines of ASCII text on top of the image, e.g. the frame time and the
 * messages of the F-keys (the menus and the HUD of the quests are drawn by
 * ui::Menu). Based on
 * http://learnopengl.com/code_viewer.php?code=in-practice/text_rendering
 */
class TextRenderer {
 public:
  /**
   * Without the font an error is printed and no text is drawn
   */
  explicit TextRenderer(const char* font_file = "Font/DejaVuSans.ttf");

  /**
   * Size of the window (framebuffer) in pixels
   */
  void Resize(int width, int height);
  /**
   * @param position Where the line begins (pixels, from the bottom left corner
   * of the window). Characters that the font does not have are left out.
   * @param scale 1: letters of 48 pixels
   */
  void Draw(const std::string& text, glm::vec2 position, float scale,
            glm::vec3 color) const;

 private:
  struct Glyph {
    GlTexture texture;
    glm::vec2 size = glm::vec2(0.0f);
    // From the point on the baseline to the top left corner
    glm::vec2 bearing = glm::vec2(0.0f);
    float advance = 0.0f;  // to the next glyph
  };
  void LoadGlyphs(const char* font_file);

  Shader shader_;
  std::map<char, Glyph> glyphs_;
  GlVertexArray vertex_array_;
  GlBuffer vertex_buffer_;
};
}  // namespace render
}  // namespace bibo

#endif  // BIBO_RENDER_TEXTRENDERER_HPP_
