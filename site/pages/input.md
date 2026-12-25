# Input

All return `1` if pressed/down, `0` otherwise. Keys are `gdk::input::KEY_*`, mouse buttons `gdk::input::BUTTON_*`.

| Function | Description |
|----------|-------------|
| `int gdk::input::keyDown(gdk::input::Key key)` | Keyboard key held |
| `int gdk::input::mouseX(void)` | Cursor X (pixels) |
| `int gdk::input::mouseY(void)` | Cursor Y (pixels) |
| `int gdk::input::mouseButtonDown(gdk::input::MouseButton button)` | Mouse button held |
| `int gdk::input::mouseWheelX(void)` | Horizontal wheel delta |
| `int gdk::input::mouseWheelY(void)` | Vertical wheel delta |
| `int gdk::input::hasTouchScreen(void)` | The game runs on a phone or a tablet: show buttons to touch |
| `int gdk::input::touchDown(int touch)` | A finger is on the screen; `touch` is its place, from 0 to `TOUCH_MAX - 1`, kept until it is lifted |
| `int gdk::input::touchX(int touch)`, `touchY` | Where it is (pixels) |
| `int gdk::input::padConnected(int pad)` | A controller, wheel or joystick at place 0 to `PAD_MAX` - 1 (plugged in or out at any time) |
| `const char* gdk::input::padName(int pad)`, `padId(int pad)` | Its name; an id of the kind of device, to keep settings by |
| `int gdk::input::padIsStandard(int pad)` | A known pad: its axes and buttons are `PAD_LEFT_X`, `PAD_A` and so on. Others have their own numbers |
| `int gdk::input::padAxisCount(int pad)`, `padButtonCount(int pad)` | How many it has (a hat is four buttons after the others) |
| `float gdk::input::padAxis(int pad, int axis)` | Sticks -1 to 1, a standard pad's triggers 0 to 1. No dead zone is taken off |
| `int gdk::input::padAxisKnown(int pad, int axis)` | 0 until the axis has told where it is (a pedal at rest may be at either end) |
| `int gdk::input::padButtonDown(int pad, int button)` | Button held |
| `int gdk::input::padRumble(int pad, float low, float high, float seconds)` | Shakes it; 0 if it can't |
