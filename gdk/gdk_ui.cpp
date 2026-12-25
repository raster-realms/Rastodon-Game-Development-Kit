#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/game/game.h>
#include <engine/ui/ui.h>
#include <platforms/gles/common/texture.h>

namespace {

static ::math::vec4 g_textColor(0.92f, 0.94f, 0.98f, 1.0f);
static ::math::vec4 g_panelColor(0.08f, 0.09f, 0.12f, 0.82f);

static ::math::vec2 g_origin(0.0f, 0.0f);

static const float UI_LINE_HEIGHT = 1.35f;

static ::ui::ui*
active_ui()
{
  if (game_instance == NULL || game_instance->graphics == NULL) {
    return NULL;
  }
  return game_instance->graphics->get_ui();
}

static ::ui::ui::text_align
map_align(int align)
{
  switch (align) {
    case gdk::ui::UI_ALIGN_CENTER:
      return ::ui::ui::TXTALIGN_CENTER;
    case gdk::ui::UI_ALIGN_RIGHT:
      return ::ui::ui::TXTALIGN_RIGHT;
    default:
      return ::ui::ui::TXTALIGN_LEFT;
  }
}

} // namespace

float
gdk::ui::screenWidth(void)
{
  ::ui::ui* ui = active_ui();
  return ui != NULL ? ui->getScreenDim(0) : 0.0f;
}

float
gdk::ui::screenHeight(void)
{
  ::ui::ui* ui = active_ui();
  return ui != NULL ? ui->getScreenDim(1) : 0.0f;
}

void
gdk::ui::Painter::setTextColor(float r, float g, float b, float a)
{
  g_textColor = ::math::vec4(r, g, b, a);
}

void
gdk::ui::Painter::setOrigin(float x, float y)
{
  g_origin = ::math::vec2(x, y);
}

void
gdk::ui::Painter::setPanelColor(float r, float g, float b, float a)
{
  g_panelColor = ::math::vec4(r, g, b, a);
}

void
gdk::ui::Painter::panel(const float x, const float y, const float w, const float h)
{
  ::ui::ui* ui = active_ui();
  if (ui == NULL) {
    return;
  }
  ui->resetStyle();
  ui->setBackgroundColor(g_panelColor);
  ui->setDrawAbsoluteBounds(
    ::math::vec4(0.0f, 0.0f, ui->getScreenDim(0), ui->getScreenDim(1)));
  ui->drawQuad(::math::vec2(w, h),
               ::math::vec2(g_origin.x + x, g_origin.y + y),
               ::math::vec3(0.0f),
               ::ui::ui::DRAWMODE_SOLIDBOX);
}

void
gdk::ui::Painter::line(const float x, const float y, const float w)
{
  ::ui::ui* ui = active_ui();
  if (ui == NULL) {
    return;
  }
  const ::math::vec4 lineColor = ::math::vec4(0.25f, 0.30f, 0.38f, 0.55f);
  ui->resetStyle();
  ui->setBackgroundColor(lineColor);
  ui->setDrawAbsoluteBounds(
    ::math::vec4(0.0f, 0.0f, ui->getScreenDim(0), ui->getScreenDim(1)));
  ui->drawQuad(::math::vec2(w, 1.0f),
               ::math::vec2(g_origin.x + x, g_origin.y + y),
               ::math::vec3(0.0f),
               ::ui::ui::DRAWMODE_SOLIDBOX);
}

void
gdk::ui::Painter::text(const float x, const float y, const float boxW, const int align,
                       const int fontH, const char* text)
{
  ::ui::ui* ui = active_ui();
  if (ui == NULL || text == NULL || fontH <= 0) {
    return;
  }
  ui->resetStyle();
  ui->setForegroundColor(g_textColor);
  ui->setDrawAbsoluteBounds(
    ::math::vec4(0.0f, 0.0f, ui->getScreenDim(0), ui->getScreenDim(1)));
  ui->drawString(::structs::string(text),
                 ::math::vec2(g_origin.x + x, g_origin.y + y),
                 ::math::vec2(g_origin.x + x + boxW, g_origin.y + y),
                 map_align(align),
                 fontH,
                 UI_LINE_HEIGHT);
}

void
gdk::ui::Painter::image(int texture, const float x, const float y, const float w, const float h)
{
  ::ui::ui* ui = active_ui();
  if (ui == NULL || texture <= 0 || texture >= gdk_rt::MAX_GDK_TEXTURES) {
    return;
  }
  ::gl::texture* tex = gdk_rt::state().textures[texture];
  if (tex == NULL) {
    return;
  }
  ui->resetStyle();
  ui->setDrawAbsoluteBounds(
    ::math::vec4(0.0f, 0.0f, ui->getScreenDim(0), ui->getScreenDim(1)));
  ui->bindImage(tex->id());
  ui->m_force_render = true; // (drawn now, with this image bound)
  // (textures load bottom row first: v runs up the image)
  ui->setUVs(::math::vec2(0.0f, 1.0f), ::math::vec2(1.0f, 1.0f), ::math::vec2(0.0f, 0.0f), ::math::vec2(1.0f, 0.0f));
  ui->drawQuad(::math::vec2(w, h), ::math::vec2(g_origin.x + x, g_origin.y + y), ::math::vec3(0.0f), ::ui::ui::DRAWMODE_IMAGE);
  ui->m_force_render = false;
  ui->unbindImage(tex->id());
}

float
gdk::ui::textLineHeight(int fontH)
{
  return UI_LINE_HEIGHT * (float)fontH;
}

// the GDK's own way to make the one painter
struct gdk::ui::PainterAccess
{
  static void draw(gdk::LoopDelegate* delegate, gdk::DrawUIFunction drawUI)
  {
    gdk::ui::Painter painter;
    if (drawUI != NULL) {
      drawUI(painter);
    }
    if (delegate != NULL) {
      delegate->drawUI(painter);
    }
  }
};

void
gdk_rt::draw_ui_frame()
{
  gdk::ui::PainterAccess::draw(gdk_rt::active_loop_delegate(), gdk_rt::active_draw_ui());
}
