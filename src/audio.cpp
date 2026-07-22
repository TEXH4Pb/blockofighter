#include "main.h"

#include <string.h>
#include <stdio.h>

#include "audio.h"

#define SOUND_FADENONE 0
#define SOUND_FADEIN 1
#define SOUND_FADEOUT 2

struct soundlist {
  Sound *sound;
  soundlist *next;
};

soundlist *allsounds = NULL;

// SDL_mixer exposes a single shared music channel. Track which Sound
// currently owns it, so that a stale track (e.g. the menu music fading out
// after the fight music already started) does not halt/replace the new one.
static Sound *currentMusic = NULL;

Sound::Sound(Sound *source) {
  memcpy(this, source, sizeof(Sound));
  soundlist *node = new soundlist;
  node->sound = this;
  node->next = allsounds;
  allsounds = node;
}

Sound::Sound(char *filename) {
  load(filename, SOUNDTYPE_AUTODETECT, false);
  // printf("%s: %p, %p, %p, %p\n", filename, this, stream, sample, module);
}

Sound::Sound(char *filename, int type) { load(filename, type, false); }

Sound::Sound(char *filename, bool loops) {
  load(filename, SOUNDTYPE_AUTODETECT, loops);
  // printf("%s: %p, %p, %p, %p\n", filename, this, stream, sample, module);
}

Sound::Sound(char *filename, int type, bool loops) {
  load(filename, type, loops);
}

bool endsWith(char *str1, char *str2) {
  char *str3 = str1 + strlen(str1) - strlen(str2);
#ifdef WIN32
  if (stricmp(str3, str2))
    return false;
#else
  if (strcasecmp(str3, str2))
    return false;
#endif
  else
    return true;
}

void Sound::load(char *filename, int type, bool loops) {
  this->filename = filename;
  if (type == SOUNDTYPE_AUTODETECT) {
    if (endsWith(filename, "mp3") || endsWith(filename, "mp2") ||
        endsWith(filename, "ogg"))
      type = SOUNDTYPE_STREAM;

    if (endsWith(filename, "wav") || endsWith(filename, "raw"))
      type = SOUNDTYPE_SAMPLE;

    if (endsWith(filename, "s3m") || endsWith(filename, "xm") ||
        endsWith(filename, "it") || endsWith(filename, "mid") ||
        endsWith(filename, "rmi") || endsWith(filename, "sgr") ||
        endsWith(filename, "mod"))
      type = SOUNDTYPE_MODULE;
  }
  music = NULL;
  chunk = NULL;
  this->type = type;
  // SDL_mixer unifies modules and streams as "music".
  if (type == SOUNDTYPE_MODULE || type == SOUNDTYPE_STREAM) {
    music = Mix_LoadMUS(filename);
    if (!music)
      fprintf(stderr, "Mix_LoadMUS(%s): %s\n", filename, Mix_GetError());
  } else if (type == SOUNDTYPE_SAMPLE) {
    chunk = Mix_LoadWAV(filename);
    if (!chunk)
      fprintf(stderr, "Mix_LoadWAV(%s): %s\n", filename, Mix_GetError());
  }
  this->loops = loops;
  stopcallback = NULL;
  soundlist *node = new soundlist;
  node->sound = this;
  node->next = allsounds;
  allsounds = node;
  minduration = 0;
  setVolume(1.0);
}

bool Sound::play() {
  // printf("Playing %s: %p, %p, %p, %p\n", filename, this, stream, sample,
  // module);
  if (minduration > 0)
    return false;
  running = true;
  finished = false;
  fademode = SOUND_FADENONE;
  minduration = 0;
  if (type == SOUNDTYPE_MODULE || type == SOUNDTYPE_STREAM) {
    if (music) {
      currentMusic = this; // take ownership of the shared music channel
      Mix_VolumeMusic((int)(volume * 128));
      Mix_PlayMusic(music, loops ? -1 : 1);
    }
  } else if (type == SOUNDTYPE_SAMPLE) {
    if (chunk) {
      channel = Mix_PlayChannel(-1, chunk, loops ? -1 : 0);
      if (channel >= 0)
        Mix_Volume(channel, (int)(volume * 128));
      if (!loops) {
        running = false;
        finished = false;
      }
    }
  }
  // printf("Done: %f\n", volume);
  return true;
}

void Sound::play(int minduration) {
  if (play())
    this->minduration = minduration;
}

void Sound::stop() {
  if (type == SOUNDTYPE_MODULE || type == SOUNDTYPE_STREAM) {
    // Only the owner may halt the shared music channel.
    if (this == currentMusic) {
      Mix_HaltMusic();
      currentMusic = NULL;
    }
  } else if (type == SOUNDTYPE_SAMPLE) {
    if (channel >= 0)
      Mix_HaltChannel(channel);
  }
}

void Sound::setVolume(float volume) {
// printf("Volume %s: %f\n", filename, volume);
  if (type == SOUNDTYPE_MODULE || type == SOUNDTYPE_STREAM) {
    if (this == currentMusic)
      Mix_VolumeMusic((int)(volume * 128));
  } else if (type == SOUNDTYPE_SAMPLE) {
    if (channel >= 0)
      Mix_Volume(channel, (int)(volume * 128));
  }
  this->volume = volume;
}

void Sound::setStopCallback(STOPCALLBACK callback) {
  stopcallback = callback;
  // SDL_mixer has a single global music-finished hook; end-of-sound
  // detection is instead handled via isFinished()/update() polling.
}

void Sound::setFinished(void) { finished = true; }

bool Sound::isFinished(void) {
  if (type == SOUNDTYPE_MODULE || type == SOUNDTYPE_STREAM) {
    // Another track has since taken over the shared music channel, so this
    // one is effectively finished.
    if (this != currentMusic)
      return true;
    // Music finished naturally (only meaningful for non-looping tracks).
    if (!Mix_PlayingMusic())
      return true;
  } else if (type == SOUNDTYPE_SAMPLE) {
    // NOT SUPPORTED (matches original): one-shot samples do not poll.
  }
  return false;
}

void Sound::update(void) {
  if (running) {
    if (isFinished()) {
      running = false;
      if (stopcallback != NULL)
        stopcallback(this);
    } else {
      if (fademode == SOUND_FADEIN) {
        if (fadepos < fadetarget) {
          fadepos++;
          setVolume((float)fadepos / fadetarget);
        } else
          fademode = SOUND_FADENONE;
      }
      if (fademode == SOUND_FADEOUT) {
        if (fadepos < fadetarget) {
          fadepos++;
          setVolume(1.0 - (float)fadepos / fadetarget);
        } else {
          fademode = SOUND_FADENONE;
          stop();
        }
      }
    }
  }
  if (minduration > 0)
    minduration--;
}

void Sound::fadeIn(int length) {
  fademode = SOUND_FADEIN;
  fadepos = 0;
  fadetarget = length;
}

void Sound::fadeOut(int length) {
  if (fademode == SOUND_FADEIN) {
    float percent = 1.0 - (float)fadepos / fadetarget;
    fadepos = fadetarget * percent;
  }
  fadepos = 0;
  fadetarget = length;
  fademode = SOUND_FADEOUT;
}

void initAudio(void) {
  if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) < 0)
    fprintf(stderr, "Mix_OpenAudio: %s\n", Mix_GetError());
  // Match the original FMOD setup (32 software channels for samples).
  Mix_AllocateChannels(32);
}

void uninitAudio(void) {
  Mix_CloseAudio();
}

void updateAudio(void) {
  soundlist *node = allsounds;
  while (node != NULL) {
    Sound *sound = node->sound;
    sound->update();
    node = node->next;
  }
}
