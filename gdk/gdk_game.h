#ifndef GDK_GAME_H_
#define GDK_GAME_H_

#include <engine/game/game.h>

namespace gdk_app {

class game : public ::game
{
public:
  game();
  virtual ~game();

protected:
  virtual bool on_game_init();
  virtual bool on_game_uninit();
  virtual bool update_game();
  virtual bool update_ui_state();
};

} // namespace gdk_app

#endif
