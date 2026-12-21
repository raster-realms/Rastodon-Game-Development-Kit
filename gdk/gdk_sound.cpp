// Sounds and music: files decoded and mixed by the engine's mixer, played on
// SDL's audio device. The device opens the first time a sound plays, so a game
// that never plays one (or has its own audio) is not touched.
#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/platf.h>
#include <engine/settings.h>
#include <engine/sound.h>

#include <SDL2/SDL.h>

namespace {

// a handle: which slot and how often the slot was used, so an old handle of a
// sound that ended no longer reaches the one that plays there now
const int kSlotBits = 6; // 64 > SND_CHANNELS_MAX

struct slot
{
  ::sound::sample* sample;
  int generation;
};

slot g_slots[SND_CHANNELS_MAX];
SDL_AudioDeviceID g_device = 0;
bool g_triedDevice = false;
bool g_initedSdlAudio = false;
float g_masterSounds = 1.0f;
float g_masterMusic = 1.0f;

::sound::sound*
mixer()
{
  return ::sound::sound::instance();
}

// the audio thread, with the device locked: a sound that ended frees its slot
void
onChannelEnd(::sound::sample* sample)
{
  for (int i = 0; i < SND_CHANNELS_MAX; ++i) {
    if (g_slots[i].sample == sample) {
      g_slots[i].sample = NULL;
    }
  }
}

void SDLCALL
fillAudio(void*, Uint8* stream, int len)
{
  // two 16 bit samples a frame, left and right: the mixer's own frames
  mixer()->fill((::sound::frame*)stream, len / (int)sizeof(::sound::frame));
}

void
applyMasterVolumes()
{
  mixer()->soundSettings.soundVolume = g_masterSounds * ::sound::sound_settings::SND_MAX_VOLUME;
  mixer()->soundSettings.musicVolume = g_masterMusic * ::sound::sound_settings::SND_MAX_VOLUME;
}

bool
openDevice()
{
  if (g_device != 0) {
    return true;
  }
  if (g_triedDevice) {
    return false;
  }
  g_triedDevice = true;

  if (!SDL_WasInit(SDL_INIT_AUDIO)) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
      mLOG(::platf::log_type::WARNING, "No sound: %s", SDL_GetError());
      return false;
    }
    g_initedSdlAudio = true;
  }

  mixer()->init();
  mixer()->callback = onChannelEnd;
  mixer()->soundSettings.reverb = 0; // no echo unless a game asks for it
  applyMasterVolumes();
  for (int i = 0; i < SND_CHANNELS_MAX; ++i) {
    g_slots[i].sample = NULL;
  }

  SDL_AudioSpec want, have;
  SDL_zero(want);
  want.freq = SND_FREQ;
  want.format = AUDIO_S16SYS;
  want.channels = 2;
  want.samples = 1024;
  want.callback = fillAudio;
  // (SDL converts, should the device want something else)
  g_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if (g_device == 0) {
    mLOG(::platf::log_type::WARNING, "No sound: %s", SDL_GetError());
    mixer()->deinit();
    return false;
  }
  SDL_PauseAudioDevice(g_device, 0);
  return true;
}

// what the mixer holds is used by the audio thread too: changed only while it waits
class device_lock
{
public:
  device_lock() { if (g_device != 0) SDL_LockAudioDevice(g_device); }
  ~device_lock() { if (g_device != 0) SDL_UnlockAudioDevice(g_device); }
};

::sound::sample*
find(int sound)
{
  const int index = (sound & ((1 << kSlotBits) - 1)) - 1;
  const int generation = sound >> kSlotBits;
  if (sound <= 0 || index < 0 || index >= SND_CHANNELS_MAX ||
      g_slots[index].generation != generation) {
    return NULL;
  }
  return g_slots[index].sample;
}

// the file's bytes, from the path as given or under the data folder
char*
readFile(const char* file, _size* size)
{
  ::structs::string path(file);
  if (!::platf::fileExists(path.cstr()) && global_settings != NULL) {
    path = global_settings->data_dir + file;
  }
  if (!::platf::fileExists(path.cstr())) {
    return NULL;
  }
  ::platf::file_ifc* f = ::platf::openFile(path.cstr(), "rb");
  if (f == NULL) {
    return NULL;
  }
  *size = f->totalSize();
  char* bytes = *size > 0 ? new char[*size] : NULL;
  if (bytes != NULL && f->read(bytes, 1, *size) != *size) {
    delete[] bytes;
    bytes = NULL;
  }
  ::platf::discardFile(f);
  return bytes;
}

int
playFile(const char* file, float volume, int loop, bool music)
{
  if (file == NULL || file[0] == '\0' || !openDevice()) {
    return 0;
  }
  _size size = 0;
  char* bytes = readFile(file, &size);
  if (bytes == NULL) {
    mLOG(::platf::log_type::WARNING, "No sound file %s.", file);
    return 0;
  }
  // decoded before the lock: opening an ogg or an mp3 takes a moment
  int flags = (loop != 0 ? ::sound::LOOP : 0) | (music ? ::sound::MUSIC : 0);
  volume = ::math::clamp(volume, 0.0f, 1.0f);

  device_lock lock;
  int index = -1;
  for (int i = 0; i < SND_CHANNELS_MAX && index < 0; ++i) {
    if (g_slots[i].sample == NULL) {
      index = i;
    }
  }
  if (index < 0) {
    delete[] bytes;
    mLOG(::platf::log_type::WARNING, "No free sound channel for %s.", file);
    return 0;
  }
  // (the stream owns the bytes, the decoder copies them)
  ::sound::sample* s = mixer()->play(new ::res::stream(bytes, size), NULL, volume, 1.0f, flags, -1);
  if (s == NULL) {
    mLOG(::platf::log_type::WARNING, "Can't play %s: is it ogg or mp3?", file);
    return 0;
  }
  slot& sl = g_slots[index];
  sl.sample = s;
  sl.generation = (sl.generation + 1) & 0xFFFFFF;
  if (sl.generation == 0) {
    sl.generation = 1;
  }
  return (sl.generation << kSlotBits) | (index + 1);
}

} // namespace

namespace gdk_rt {

void
shutdown_sound()
{
  if (g_device != 0) {
    SDL_CloseAudioDevice(g_device); // waits for the audio thread
    g_device = 0;
    mixer()->deinit();
  }
  if (g_initedSdlAudio) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    g_initedSdlAudio = false;
  }
  for (int i = 0; i < SND_CHANNELS_MAX; ++i) {
    g_slots[i].sample = NULL;
  }
  g_triedDevice = false;
}

} // namespace gdk_rt

int
gdk::sound::playSound(const char* file, float volume, int loop)
{
  return playFile(file, volume, loop, false);
}

int
gdk::sound::playMusic(const char* file, float volume, int loop)
{
  return playFile(file, volume, loop, true);
}

void
gdk::sound::stopSound(int sound, float fadeSeconds)
{
  device_lock lock;
  ::sound::sample* s = find(sound);
  if (s == NULL) {
    return;
  }
  if (fadeSeconds > 0.0f) {
    s->setVolume(-1.0f, fadeSeconds); // down to 0, then it stops
  } else {
    s->stop();
  }
}

void
gdk::sound::stopAllSounds(void)
{
  device_lock lock;
  for (int i = 0; i < SND_CHANNELS_MAX; ++i) {
    if (g_slots[i].sample != NULL) {
      g_slots[i].sample->stop();
    }
  }
}

void
gdk::sound::setSoundVolume(int sound, float volume, float seconds)
{
  device_lock lock;
  ::sound::sample* s = find(sound);
  if (s != NULL) {
    s->setVolume(::math::clamp(volume, 0.0f, 1.0f), seconds);
  }
}

float
gdk::sound::soundVolume(int sound)
{
  device_lock lock;
  ::sound::sample* s = find(sound);
  return s != NULL ? s->volume : 0.0f;
}

void
gdk::sound::setSoundPitch(int sound, float pitch)
{
  device_lock lock;
  ::sound::sample* s = find(sound);
  if (s != NULL) {
    s->pitch = ::math::clamp(pitch, 0.0f, SND_PITCH_MAX);
  }
}

void
gdk::sound::pauseSound(int sound, int paused)
{
  device_lock lock;
  ::sound::sample* s = find(sound);
  if (s == NULL) {
    return;
  }
  if (paused != 0) {
    s->pause();
  } else {
    s->resume();
  }
}

int
gdk::sound::isSoundPlaying(int sound)
{
  device_lock lock;
  ::sound::sample* s = find(sound);
  return s != NULL && s->isPlaying ? 1 : 0;
}

void
gdk::sound::setMasterSoundVolume(float volume)
{
  device_lock lock;
  g_masterSounds = ::math::clamp(volume, 0.0f, 1.0f);
  applyMasterVolumes();
}

void
gdk::sound::setMasterMusicVolume(float volume)
{
  device_lock lock;
  g_masterMusic = ::math::clamp(volume, 0.0f, 1.0f);
  applyMasterVolumes();
}

float
gdk::sound::masterSoundVolume(void)
{
  return g_masterSounds;
}

float
gdk::sound::masterMusicVolume(void)
{
  return g_masterMusic;
}

int
gdk::sound::soundChannelsInUse(void)
{
  device_lock lock;
  int used = 0;
  for (int i = 0; i < SND_CHANNELS_MAX; ++i) {
    used += g_slots[i].sample != NULL ? 1 : 0;
  }
  return used;
}

int
gdk::sound::soundChannelsMax(void)
{
  return SND_CHANNELS_MAX;
}

int
gdk::sound::hasSoundDevice(void)
{
  return g_device != 0 ? 1 : 0;
}
