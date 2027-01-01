/* Main function of the game. Calls all initialisation routines and
   then starts the selection menu.
*/

#include <tank.h>
#include <string.h>
#include <float.h>
#include <sys/farptr.h>
#include <go32.h>

/* We're only using 8 bit color from Allegro */

DECLARE_COLOR_DEPTH_LIST(COLOR_DEPTH_8);

extern menustruct mm[];

int missing=FALSE, unused=FALSE, debug=FALSE, lock_maps=FALSE;
int get_info=FALSE, invunerable=FALSE, unlimited_lock=FALSE;
int setup_game=FALSE, no_mission_fail=FALSE, unlimited_weapons=FALSE;
int use_phone=FALSE;
static char *online_host=NULL, *online_join=NULL;
int unlock_maps=TRUE;	/* maps can always be opened in the editor */
int shareware=FALSE;

static void test_keyboard(void)
{ unsigned k;

  printf("Testing keyboard: ");

  do
  { k = wait_key();
    printf("%.4x ", k);
  } while (k != RKEY_ESC);

  printf("\n\nTesting complete.\n");
  exit(0);
}

int main(int argc, char **argv)
{
  /* Go to the directory with the data files */

  ta_find_data(argv[0]);

  setvbuf(stdout, NULL, _IONBF, 0);

  printf("Tank Arena - Copyrights (C) 1996-1998 3.14 Software (Compiled: " __DATE__ ").\n\n");

  /* Start keyboard driver */

  if (!init_keyboard())
    error("Unable to install keyboard driver.\n");

  atexit(deinit_keyboard);
  
  /* scan parameters */

  for (; argc>1; argc--)
  {
    if (stricmp(argv[argc-1], "-SETUP")==0)
     setup_game=TRUE;

    else if (stricmp(argv[argc-1], "-KEYTEST")==0)
     test_keyboard();

    else if (stricmp(argv[argc-1], "-DEBUG")==0)
     debug=TRUE;

    else if (stricmp(argv[argc-1], "-PHONE")==0)
     use_phone=TRUE;

    else if (stricmp(argv[argc-1], "-HOST")==0)
     online_host="";

    else if (strnicmp(argv[argc-1], "-HOST=", 6)==0)
     online_host=argv[argc-1]+6;

    else if (strnicmp(argv[argc-1], "-JOIN=", 6)==0)
     online_join=argv[argc-1]+6;

    else if (stricmp(argv[argc-1], "-INFO")==0)
     get_info=TRUE;
     
    else if (!shareware && stricmp(argv[argc-1], "-MISSING")==0)
     missing=TRUE;

    else if (!shareware && stricmp(argv[argc-1], "-UNUSED")==0)
     unused=TRUE;

    else if (!shareware && stricmp(argv[argc-1], "-AUTOLOCK")==0)
     lock_maps=TRUE;
    
    else if (!shareware && stricmp(argv[argc-1], "-GOD")==0)
     invunerable=TRUE;

    else if (!shareware && stricmp(argv[argc-1], "-NOLOCKLIMIT")==0)
     unlimited_lock=TRUE;

    else if (!shareware && stricmp(argv[argc-1], "-NOFAIL")==0)
     no_mission_fail=TRUE;

    else if (!shareware && stricmp(argv[argc-1], "-LOADSOFWEAPONS")==0)
     unlimited_weapons=TRUE;

    else if (!shareware && stricmp(argv[argc-1], "-CODES")==0)
     list_codes();

    else if (!shareware && stricmp(argv[argc-1], "-UNLOCK")==0)
     unlock_maps=TRUE;
    
    else printf("Unrecognised option: %s\n\n", argv[argc-1]);
  }

  /* Allegro init */

  allegro_init();	  

  /* Set default configuration file */

  set_config_file("tank.cfg");

  /* Phones as controllers */

  if (use_phone)
    ta_phone_start();

  /* Install game timer */
  
  init_game_timer();

  /* initialize random generator */

  srandom(time(NULL));

  /* Read settings from tank.cfg */
  
  read_settings();

  /* Join the online game of somebody else? Then this program only shows
     what the host sends. */

  if (online_join!=NULL)
  {
    init_sound_card();
    init_sounds();
    set_volume(sound_volume, 0);

    switch (ta_online_join(online_join))
    { case ONLINE_NO_CONNECTION:
       error("Unable to connect to %s.\n", online_join);

      case ONLINE_LOST:
       error("The connection with the host is lost.\n");
    }

    exit(0);
  }

  if (online_host!=NULL)
    ta_online_host(online_host);

  /* Start setup screen? */

  if (setup_game)
    setup_hardware();

  /* Init hardware */

  init_various_graph();

  if (!get_info)
  {
    init_joystick();
    init_night_mission();
    init_screen_buffer();
    init_sound_card();
  }

  do_gamma_correction();

  /* initialize graphics, we're using the init call from allegro, so we
     can use both my own functions and the allegro functions
   */

  fade_out(3);

  set_gfx_mode(GFX_VGA, 320, 200, 0, 0);

  /* Get info? */

  if (get_info)
  {
    arena_info();

    error("Overview of currently supported command line options:\n\n"
	  "-SETUP          Enter the setup menu.\n"
	  "-INFO           Displays the help file.\n"
	  "-PHONE          Use phones on the same network as controllers.\n"
	  "-HOST           Host an online game, -HOST=port for another port.\n"
	  "-JOIN=address   Join the online game of a host.\n"
	  "-DEBUG          Displays memory consumption and frame rate.\n"
	  "                Might give extra errors during game play.\n\n");
  }

  /* Start game */

  init_player("DATA/TUNE.MID");
  write_title();
  
  do
  {
    menu(mm);

    message("EXIT TO DOS? (Y/N)");

  } while (wait_yesno()==RKEY_N);

  save_settings();

  fade_out(3);

  return(0);
}
