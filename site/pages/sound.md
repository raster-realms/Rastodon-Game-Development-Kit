# Sound

Sounds and music from **ogg** and **mp3** files. Up to 32 play at once, mixed together, on the computer's default audio device. The device opens when the first sound plays: a game that never plays one doesn't use it.

A file is found as its path is given, and otherwise under the data folder ([Init config](init-config.md)). Mono or stereo, at any rate (44.1 or 48 kHz, say): each plays at the right speed.

Each sound has a handle, as objects do. Once a sound ends, or is stopped, its handle reaches nothing: the functions do nothing with it, `isSoundPlaying` says `0`.

| Function | What it does |
|---|---|
| `int gdk::sound::playSound(const char* file, float volume = 1.0f, int loop = 0)` | Plays a file: `volume` 0..1, `loop` `1` starts it over at its end until it's stopped. The sound's handle, or `0` when it can't play: no such file, not ogg or mp3, all 32 channels busy, no audio device. |
| `int gdk::sound::playMusic(const char* file, float volume = 1.0f, int loop = 1)` | The same for music: it has its own master volume, so players can set music and sounds apart. |
| `void gdk::sound::stopSound(int sound, float fadeSeconds = 0.0f)` | Stops it at once, or fading out over `fadeSeconds`. |
| `void gdk::sound::stopAllSounds(void)` | Stops them all at once. |
| `void gdk::sound::setSoundVolume(int sound, float volume, float seconds = 0.0f)` | Its volume 0..1, at once, or fading to it over `seconds`. |
| `float gdk::sound::soundVolume(int sound)` | Its volume now: during a fade, where the fade is. |
| `void gdk::sound::setSoundPitch(int sound, float pitch)` | Above `1` faster and higher, below `1` slower and lower, `0` to `4`. An engine's sound, say, follows its revs. |
| `void gdk::sound::pauseSound(int sound, int paused)` | `1` holds it where it is, `0` goes on from there. |
| `int gdk::sound::isSoundPlaying(int sound)` | `1` while it plays, paused too; `0` once it ended or was stopped. |
| `void gdk::sound::setMasterSoundVolume(float volume)` | The volume of all sounds, 0..1 (default `1`), for a settings menu. |
| `void gdk::sound::setMasterMusicVolume(float volume)` | The same for all music. |
| `float gdk::sound::masterSoundVolume(void)`, `masterMusicVolume(void)` | What they're set to. |
| `int gdk::sound::soundChannelsInUse(void)` | How many sounds play now. |
| `int gdk::sound::soundChannelsMax(void)` | How many can play at once: `32`. |
| `int gdk::sound::hasSoundDevice(void)` | `1` once the audio device is open. |

### Fading music in and out

Music that starts silent and fades in over two seconds, then fades out when the level ends:

```cpp
int music = gdk::sound::playMusic("music/level1.ogg", 0.0f);
gdk::sound::setSoundVolume(music, 1.0f, 2.0f);

// ... the level ends:
gdk::sound::stopSound(music, 2.0f);
```

### A sound on a key

```cpp
if (jumped) {
  gdk::sound::playSound("sounds/jump.ogg", 0.8f);
}
```

Sounds that overlap each take a channel: a sound played often while others go on can use them up. `playSound` then gives `0`, and the log says so.

The samples program's `n` sample is a sound settings panel built on these.
