/* Tank Arena SDL3 port: sound.

   A small mixer for the 8 bit samples of the game. Volume and pan are
   0..255 and freq is relative to 1000, as with Allegro's play_sample.

   The music of the game is in MIDI files. SDL can't play MIDI by itself,
   so there is no music yet (see ta_play_music).
*/

#include <SDL3/SDL.h>

#include <tank.h>

#define MIX_FREQ	44100
#define NUM_VOICES	24
#define MIX_FRAMES	512

typedef struct
{ SAMPLE *sample;
  double pos, step;
  int left, right;
} voicetype;

int ta_sound_ok = FALSE;

static SDL_AudioStream *stream;
static voicetype voice[NUM_VOICES];
static int master_volume = 255;

static void SDLCALL mix(void *userdata, SDL_AudioStream *s, int additional, int total)
{
  static int acc[MIX_FRAMES * 2];
  static Sint16 out[MIX_FRAMES * 2];
  int frames, n, i, v, a;
  voicetype *vc;

  (void)userdata, (void)total;

  for (frames = additional / 4; frames > 0; frames -= n)
  {
    n = frames > MIX_FRAMES? MIX_FRAMES:frames;

    memset(acc, 0, sizeof(int) * n * 2);

    for (v = 0, vc = voice; v < NUM_VOICES; v++, vc++)
      if (vc->sample != NULL)
      {
	for (i = 0; i < n && vc->pos < vc->sample->len; i++, vc->pos += vc->step)
	{
	  a = (int)vc->sample->data[(int)vc->pos] - 128;

	  acc[i * 2] += a * vc->left;
	  acc[i * 2 + 1] += a * vc->right;
	}

	if (vc->pos >= vc->sample->len)
	  vc->sample = NULL;
      }

    /* sample (-128..127) * volume (0..255) * master (0..255) is 23 bits,
       bring this back to 16 bit with some room for several sounds at once */

    for (i = 0; i < n * 2; i++)
    {
      a = (int)((long long)acc[i] * master_volume / 384);

      out[i] = a > 32767? 32767:(a < -32768? -32768:a);
    }

    SDL_PutAudioStreamData(s, out, n * 4);
  }
}

int install_sound(void)
{
  SDL_AudioSpec spec;

  spec.format = SDL_AUDIO_S16;
  spec.channels = 2;
  spec.freq = MIX_FREQ;

  stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, mix, NULL);

  if (stream == NULL)
    return(-1);

  SDL_ResumeAudioStreamDevice(stream);

  ta_sound_ok = TRUE;

  return(0);
}

void set_volume(int digi, int midi)
{
  (void)midi;

  if (digi >= 0 && stream != NULL)
  {
    SDL_LockAudioStream(stream);
    master_volume = digi > 255? 255:digi;
    SDL_UnlockAudioStream(stream);
  }
}

void play_sample(SAMPLE *s, int vol, int pan, int freq, int loop)
{
  int v, best = 0;
  double left = 0;

  (void)loop;

  if (stream == NULL || s == NULL || s->len <= 0)
    return;

  SDL_LockAudioStream(stream);

  /* Take a free voice, or else the one that is nearly done */

  for (v = 0; v < NUM_VOICES; v++)
  {
    if (voice[v].sample == NULL)
    {
      best = v;
      break;
    }

    if (v == 0 || (voice[v].sample->len - voice[v].pos) / voice[v].step < left)
    {
      best = v;
      left = (voice[v].sample->len - voice[v].pos) / voice[v].step;
    }
  }

  voice[best].sample = s;
  voice[best].pos = 0;
  voice[best].step = (double)s->freq * freq / 1000 / MIX_FREQ;
  voice[best].left = vol * (255 - pan) / 255;
  voice[best].right = vol * pan / 255;

  if (voice[best].step <= 0)
    voice[best].sample = NULL;

  SDL_UnlockAudioStream(stream);
}

void ta_play_music(const char *fn)
{
  (void)fn;
}
