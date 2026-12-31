/* Functions to load/commence playing music/samples. Sounds are created
   either at a fixed location or relative to an object. In each case the
   distance to the players tank is used to compute the volume. In stereo
   mode, player 1 hears through the left channel and player 2 through
   the right channel.
*/

#include <tank.h>
#include <math.h>
#include <string.h>

int sound_volume = 255, music_volume = 255;

static DATAFILE *wav;

void init_player(char *tune)
{
  static char *tn = "";

  if (stricmp(tn, tune) == 0)
    return;

  ta_play_music(tune);
  tn = tune;
}

void init_sound_card(void)
{
  if (install_sound() != 0)
    printf("Sound initialisation failed!\n\n");

  set_volume(0, music_volume);
}

void init_sounds(void)
{ 
  if (!ta_sound_ok)
    return;

  wav = load_datafile("DATA/SOUND.DAT");

  if (wav == 0)
    error("Unable to open DATA/SOUND.DAT!\n");
}

/* How loud a sound is at a distance */

static int volume_at(int d)
{
  if (d < 100) return(255);
  if (d < 612) return((612-d)/2);

  return(0);
}

/* A sound that comes from the host of an online game */

void play_sound_direct(int sample, int vol, int pan, int freq)
{
  int n;

  if (!ta_sound_ok || wav == NULL)
    return;

  for (n = 0; wav[n].type != -1; n++);

  if (sample >= 0 && sample < n && wav[sample].dat != NULL)
    play_sample(wav[sample].dat, vol, pan, freq, FALSE);
}

void create_sound_absolute(int x, int y, int sample)
{
  int vol, pan = 128, d = 612, d1, d2, freq;

  if (!ta_sound_ok || wav == NULL || !game.running)
    return;

  /* Online each player has its own computer, and hears what is near its
     own tank: player 2 here, player 1 on the other side */

  if (online_split && wav[sample].dat != NULL)
  {
    freq = 900+rnd(200);

    if (game.tk[1]!=NULL && (vol = volume_at(distance(x-game.tk[1]->x, y-game.tk[1]->y))) > 32)
      play_sample(wav[sample].dat, vol, 128, freq, FALSE);

    if (game.tk[0]!=NULL && (vol = volume_at(distance(x-game.tk[0]->x, y-game.tk[0]->y))) > 32)
      ta_online_sound(sample, vol, 128, freq);

    return;
  }

  if (wav[sample].dat != NULL)
  {
    switch(game.mode)
    {
      case SINGLE:
       if (game.tk[0]!=NULL)
	 d = distance(x-game.tk[0]->x, y-game.tk[0]->y);
       break;

      case DUAL:
      case DUALVC:
	if (game.tk[0]!=NULL)
	{
	  d1 = distance(x-game.tk[0]->x, y-game.tk[0]->y);
	  if (d1 > 612) d1 = 612;
	} else d1 = 612;

       if (game.tk[1]!=NULL)
       {
	 d2 = distance(x-game.tk[1]->x, y-game.tk[1]->y);
	 if (d2 > 612) d2 = 612;
       } else d2 = 612;

       d = min(d1, d2);
       pan = -(612-d1)/4+(612-d2)/4+128;
       if (pan<0) pan=0;
       if (pan>255) pan=255;
       break;

      case MAP:
       break;
    }

    if (d < 100) vol = 255;
    else if (d < 612) vol = (612-d)/2;
    else vol = 0;

    if (vol > 32)
    {
      freq = 900+rnd(200);

      play_sample(wav[sample].dat, vol, pan, freq, FALSE);
      ta_online_sound(sample, vol, pan, freq);
    }
  }
}
