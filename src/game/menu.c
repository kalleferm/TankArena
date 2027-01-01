/* The main menu system. */

#include <tank.h>

void edit_map(void);
void dual_game(void);
void dual_v_computer_game(void);
void single_game(void);

static void select_rounds(void);
static void select_laps(void);
static void enable_losers_tank(void);
static void new_game(void);
static void game_options(void);
static void gamma_correction(void);
static void music_vol(void);
static void sound_vol(void);
static void keys_info(void);
static void multiplayer(void);
static void host_game(void);
static void stop_hosting(void);
static void join_game(void);

extern int gamcor;

int ctrl[2]={0, 0}, lose=0, rnds=3, race_laps=3;

char join_address[41]="";	/* the host that was joined last */

static int leave_menu=FALSE;	/* set by a menu function: leave the menu it is in */

#define MENU_REDRAW 0xfffe	/* not a key: the menu has to be written again */

static int voltab[]={0, 85, 170, 255};

/* These menu lines are changed when an option is selected */

static char laps_str[]="Race consists of \xEC laps",
	    rounds_str[]="Match consists of \xEC rounds",
	    gamma_str[40]="Gamma correction ??";

static char *loser[]={"Losers tank disabled",
		      "Losers tank enabled at 1 loss",
		      "Losers tank enabled at 3 losses"},

	    *svol[]={"Sound off",
		     "Sound volume - Low",
		     "Sound volume - Medium",
		     "Sound volume - High"},

	    *mvol[]={"Music off",
		     "Music volume - Low",
		     "Music volume - Medium",
		     "Music volume - High"};

menustruct mm[]={{"MAIN MENU", NULL},
		 {"Start new game", new_game},
		 {"Multiplayer", multiplayer},
		 {"Game options", game_options},
		 {"Map editor", edit_map},
		 {"Arena info", arena_info},
		 {"Default keys", keys_info},
		 {"Exit to DOS", NULL},
		 {NULL, NULL}};

static menustruct ngame[]={{"SELECT GAME MODE", NULL},
			   {"Player VS Player mode", dual_game},
			   {"One player VS Computer mode", single_game},
			   {"Two player VS Computer mode", dual_v_computer_game},
			   {"Leave this menu", NULL},
			   {NULL, NULL}},

		  multi[]={{"MULTIPLAYER", NULL},
			   {"Host a game", host_game},
			   {"Join a game", join_game},
			   {"Leave this menu", NULL},
			   {NULL, NULL}},

		  lobby[]={{"HOST A GAME", NULL},
			   {"Deathmatch", deathmatch_game},
			   {"Player VS Player mode", dual_game},
			   {"Two player VS Computer mode", dual_v_computer_game},
			   {"Stop hosting", stop_hosting},
			   {"Leave this menu", NULL},
			   {NULL, NULL}},

		  gameop[]={{"GAME OPTIONS:", NULL},
			    {laps_str, select_laps},
			    {rounds_str, select_rounds},
			    {"", enable_losers_tank},
			    {gamma_str, gamma_correction},
			    {"", music_vol},
			    {"", sound_vol},
			    {"Leave this menu", NULL},
			    {NULL, NULL}};

/**************************** WRITE MENU **********************************/

/* Wait for a key. The menus that show who has joined are written again
   when somebody joins or leaves.
*/

static unsigned menu_key(menustruct *m)
{ int n=ta_online_connected();
  unsigned k;

  for (;;)
  { k=scan_key();

    if (k==0xffff)
    { if ((m==mm || m==lobby) && ta_online_connected()!=n)
       return(MENU_REDRAW);

      ta_idle();
    }
    else if ((k & 0x80)==0)
     return(k);
  }
}

void menu(menustruct *m)
{ int max, x0, y0, y, s=1, l;
  unsigned k;
	      
  clear(screen);

  for (;;)
  {
    x0 = 0, y0 = 180;

    for (max=1; m[max].string!=NULL; max++)
    {
      y0 -= big_height;

      l = big_length(m[max].string);
      if (x0 < l) x0 = l;
    }

    y0 /= 2;

    set_palette(pal);

    write_panel();
    m13_add_bar((280-x0)/2, y0-10, x0+40, 20+max*big_height+11, 5);
    m13_bar((290-x0)/2, y0-5, x0+30, 10+max*big_height+11, 0);
    
    textout_centre(screen, big_font, m[0].string, 160, y0, FNT_HIGH);

    /* Where to go with a phone to use it as controller */

    if (m==mm && ta_phone_address()!=NULL)
    { char str[80];

      sprintf(str, "PHONE CONTROLLER: HTTP://%s", ta_phone_address());
      strupr(str);
      m13_write_text(160-strlen(str)*3, 190, 15, "%s", str);
    }

    if ((m==mm || m==lobby) && ta_online_status()!=NULL)
      m13_write_text(160-strlen(ta_online_status())*3, 182, 15, "%s", ta_online_status());

    /* What the others have to enter to join */

    if (m==lobby && ta_online_address()!=NULL)
    { char str[120];

      sprintf(str, "YOUR ADDRESS: %s", ta_online_address());
      strupr(str);
      m13_write_text(160-strlen(str)*3, 190, 15, "%s", str);
    }

    do
    {
      for (y=1; y<max; y++)
	textout_centre(screen, big_font, m[y].string, 160, y0+11+y*big_height, s==y? FNT_HIGH:FNT_NORM);

      k=menu_key(m);

      switch(k)
      { case RKEY_UP:
	 if (s>1) s--;
	  else s=max-1;
	 break;

	case RKEY_DOWN:
	 if (s<max-1) s++;
	  else s=1;
	 break;

	case RKEY_ENTER:
	 if (m[s].funct==NULL) return;
	 m[s].funct();

	 if (leave_menu)
	 { leave_menu=FALSE;
	   return;
	 }

	 break;

	case RKEY_ESC:
	 return;
      }
    } while(k!=RKEY_ENTER && k!=MENU_REDRAW);
  }
}

/**************************** GAME OPTIONS ********************************/

static void game_options(void)
{ gameop[1].string[17]='0'+race_laps;
  gameop[2].string[18]=rnds=='~'? '\xEC':'0'+rnds;
  gameop[3].string=loser[lose];
  sprintf(gameop[4].string, "Gamma correction %d", gamcor);
  gameop[5].string=mvol[music_volume/85];
  gameop[6].string=svol[sound_volume/85];

  menu(gameop);
}

static void enable_losers_tank(void)
{ lose=(lose+1)%3;
  gameop[3].string=loser[lose];
}

static void select_rounds(void)
{ if (rnds=='~') rnds=1;
  else
  { rnds+=2;
    if (rnds>9) rnds='~';
  }

  gameop[2].string[18]=rnds=='~'? '\xEC':'0'+rnds;
}

static void select_laps(void)
{ race_laps++;
  if (race_laps>6) race_laps=1;

  gameop[1].string[17]='0'+race_laps;
}

static void gamma_correction(void)
{ gamcor++;
  if (gamcor>3) gamcor=-3;

  sprintf(gameop[4].string, "Gamma correction %d", gamcor);

  do_gamma_correction();
  set_palette(pal);
}

static void sound_vol(void)
{ sound_volume=voltab[(sound_volume/85+1)&3];
  gameop[6].string=svol[sound_volume/85];
}

static void music_vol(void)
{ music_volume=voltab[(music_volume/85+1)&3];
  gameop[5].string=mvol[music_volume/85];
  set_volume(0, music_volume);
}

/**************************** NEW GAME ************************************/

static void new_game(void)
{ menu(ngame);
}

/**************************** MULTIPLAYER *********************************/

/* A host sees the menu to start a game, until it stops being one */

static void multiplayer(void)
{ if (ta_online_hosting())
  { menu(lobby);

    if (ta_online_hosting())
     return;
  }

  menu(multi);
}

static void host_game(void)
{ if (!ta_online_host(NULL))
  { message_key("UNABLE TO HOST A GAME: THE PORT IS IN USE");
    return;
  }

  menu(lobby);

  /* Still a host: back to the main menu, where it says so */

  leave_menu=ta_online_hosting();
}

static void stop_hosting(void)
{ ta_online_unhost();
  leave_menu=TRUE;
}

/* Show what the host sends and send it the controls, until ESC */

static void join_game(void)
{ char str[80];
  int result;

  if (!read_address("HOST: ", join_address, 40) || join_address[0]==0)
   return;

  sprintf(str, "CONNECTING TO %s...", join_address);
  message(str);
  ta_poll();

  result=ta_online_join(join_address);

  set_black();
  set_gfx_mode(GFX_VGA, 320, 200, 0, 0);
  clear_key_buffer();

  if (result==ONLINE_NO_CONNECTION)
   message_key("UNABLE TO CONNECT TO THE HOST");
  else if (result==ONLINE_LOST)
   message_key("THE CONNECTION WITH THE HOST IS LOST");

  clear(screen);
}

/**************************** INFO ***************************************/

void arena_info(void)
{ FILE *f;

  f=open_file("DATA/TANK.HLP");
  view_file(f, 0, get_file_size(f));
  fclose(f);
}

void keys_info(void)
{
  FILE *f;

  f = open_file("DATA/KEYS.HLP");
  view_file(f, 0, get_file_size(f));
  fclose(f);
}

