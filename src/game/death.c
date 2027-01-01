/* Deathmatch: up to MAX_PLAYERS players in one map, everybody against
   everybody. A tank that is destroyed comes back somewhere else after a
   moment, the first player with deathmatch_kills kills wins.

   The game was made for two players. A deathmatch is the two player game
   (mode DUAL) with more views: this computer shows the view of the first
   player and the other players are on other computers (see
   src/port/online.c), each with a view of its own. The start points of
   the two player game are not used to make the tanks, that is done here.
*/

#include <tank.h>
#include <string.h>

#define tnk o->d.tk

#define TANK_OF_PLAYERS 0	/* everybody drives the standard tank */
#define RESPAWN_TRIES	80

extern char dual_map_name[];

int deathmatch_kills = 10;

/* Can a tank be put on this block? Only on open ground or road, without
   any structure.
*/

static int free_block(int x, int y)
{ int type;

  if (x<1 || y<1 || x>=map.sx-1 || y>=map.sy-1)
   return(FALSE);

  if (mapm.m[1][x+map.sx*y]!=-1 || mapm.m[2][x+map.sx*y]!=-1 ||
      strength[0][0][x+map.sx*y]!=0 || strength[1][0][x+map.sx*y]!=0)
   return(FALSE);

  type=get_type(x, y, 0);

  return(type==NOTHING || type==ROAD);
}

/* How far is the nearest thing a new tank should stay away from: other
   players count from far away, everything else only when it is close.
*/

static int room_at(int x, int y)
{ objectstruct *o;
  int d, best=MAX_LONG;

  for (o=obj; o!=NULL; o=o->next)
  { if (o->type==PLAYER_TYPE || o->type==BONUS_TYPE)
     continue;

    d=distance(o->x-x, o->y-y);

    if (o->type!=TANK_TYPE || tnk.contr.computer || tnk.shield.armor==0)
    { if (d>2*b_size) continue;
      d=0;
    }

    if (d<best) best=d;
  }

  return(best);
}

/* Find a place for a new tank: of a number of free places the one with
   the most room. The start points of the map are tried as well.
*/

static int find_place(int *px, int *py)
{ objectstruct *o;
  int i, x, y, room, best=-1;

  for (o=obj; o!=NULL; o=o->next)
   if (o->type==PLAYER_TYPE && o->d.pl.type<2 && (room=room_at(o->x, o->y))>best)
    best=room, *px=o->x, *py=o->y;

  for (i=0; i<RESPAWN_TRIES; i++)
  { x=1+rnd(map.sx-2), y=1+rnd(map.sy-2);

    if (free_block(x, y) && (room=room_at(x*b_size, y*b_size))>best)
     best=room, *px=x*b_size, *py=y*b_size;
  }

  return(best>=0);
}

static void new_tank(int player)
{ objectstruct *o;
  int x, y;

  if (!find_place(&x, &y))
   return;

  o=make_tank(NULL, TANK_OF_PLAYERS, x, y, rnd(16), player);

  game.tk[player]=o;

  control_tank(o);

  create_effect(x, y, 3, TELEPORT_SPARK);
  create_sound_absolute(x, y, SND_TELEPORT);
}

/* Called in every round of the game: give the players that lost their
   tank a new one.
*/

static void deathmatch_control(void)
{ objectstruct *o;
  int i;

  if (game.winner!=-1)
   return;

  for (i=0; i<game.players; i++)
  { o=game.tk[i];

    if (o==NULL || (tnk.shield.armor==0 && tdone(tnk.motion.dead)))
     new_tank(i);
  }
}

/* A tank of a player is destroyed, by is what hit it (a tank, or
   something that belongs to a tank) or NULL.
*/

void deathmatch_kill(objectstruct *victim, objectstruct *by)
{ int i, v=victim->d.tk.contr.num, k=-1;
  char str[30];

  if (v<0 || v>=game.players || game.winner!=-1)
   return;

  for (i=0; i<4 && by!=NULL && by->type!=TANK_TYPE; i++)
   by=by->owner;

  if (by!=NULL && by->type==TANK_TYPE && by!=victim && !by->d.tk.contr.computer)
   k=by->d.tk.contr.num;

  if (k<0 || k>=game.players || k==v)
  { create_message(victim, "YOU LOST", "YOUR TANK!");
    return;
  }

  game.kills[k]++;

  printf("Deathmatch: player %d destroyed player %d and has %d kills.\n", k+1, v+1, game.kills[k]);

  sprintf(str, "PLAYER %d", k+1);
  create_message(victim, "DESTROYED BY", str);

  sprintf(str, "PLAYER %d!", v+1);
  create_message(game.tk[k], "YOU DESTROYED", str);

  if (game.kills[k]>=deathmatch_kills)
  { game.winner=k;
    game.end_round=tinit(300);
  }
}

/* The final score, on the 320x200 screen */

static void show_score(void)
{ int order[MAX_PLAYERS], i, j, t, y;
  char str[40];

  for (i=0; i<game.players; i++)
   order[i]=i;

  for (i=0; i<game.players; i++)
   for (j=i+1; j<game.players; j++)
    if (game.kills[order[j]]>game.kills[order[i]])
     t=order[i], order[i]=order[j], order[j]=t;

  set_black();
  write_panel();

  y=100-(game.players*8+24)/2;

  m13_add_bar(80, y-10, 160, game.players*8+44, 5);
  m13_bar(85, y-5, 150, game.players*8+34, 0);

  if (game.winner>=0)
   sprintf(str, "PLAYER %d WINS!", game.winner+1);
   else strcpy(str, "DEATHMATCH STOPPED");

  m13_write_text(160-strlen(str)*3, y+2, 15, "%s", str);

  for (i=0; i<game.players; i++)
  { sprintf(str, "PLAYER %d   %2d KILLS", order[i]+1, game.kills[order[i]]);
    m13_write_text(160-strlen(str)*3, y+18+i*8, order[i]==game.winner? 15:7, "%s", str);
  }

  set_palette(pal);
  wait_key();
  clear(screen);
}

void deathmatch_game(void)
{ char str[30];
  FILE *dual;
  int done, i;

  game.mode=DUAL, game.deathmatch=TRUE, game.players=1;
  game.exit_game=FALSE;

  if (!read_string("ENTER MAP (ESC = LIST): ", dual_map_name, 8)
      && !select_from_list(dual_map_name))
  { game.deathmatch=FALSE;
    return;
  }

  dual = read_header(dual_map_name, ".MAP", "rb", &map);

  if (dual == 0)
  { message_key("FILE NOT FOUND");
    game.deathmatch=FALSE;
    return;
  }

  fclose(dual);

  /* Everybody that has joined by now plays */

  game.players=1+ta_online_start(TRUE);
  if (game.players>MAX_PLAYERS) game.players=MAX_PLAYERS;

  for (i=0; i<MAX_PLAYERS; i++)
   game.kills[i]=0, game.id[i]=i+1;

  if (!check_suitable() || !load_map(dual_map_name, TRUE))
  { ta_online_stop();
    game.deathmatch=FALSE;
    return;
  }

  /* There are no bases and no flags to capture in a deathmatch */

  game.flag_hunt=FALSE;
  game.end_round=tnever, game.winner=-1;

  init_graph();

  compute_window_size();

  for (i=0; i<game.players; i++)
  { new_tank(i);

    sprintf(str, "YOU ARE PLAYER %d", i+1);
    create_message(game.tk[i], "DEATHMATCH!", str);
  }

  if (game.tk[0]==NULL)
  { message_key("NO ROOM FOR TANKS IN THIS MAP");
    reset_game();
    ta_online_stop();
    game.deathmatch=FALSE;
    set_gfx_mode(GFX_VGA, 320, 200, 0, 0);
    return;
  }

  set_black();
  write_panel();

  game.running=TRUE;

  do
  { if (!tdone(game.end_round) && !game.exit_game)
     start_fade_in(map.night? &night_pal:&pal);
     else start_fade_out();

    do
    { game_control();
      deathmatch_control();
      write_screen();

      done=!do_fade_step();

    } while (!tdone(game.end_round) && !game.exit_game);
  } while (!done);

  reset_game();

  set_gfx_mode(GFX_VGA, 320, 200, 0, 0);

  ta_online_stop();

  show_score();

  game.deathmatch=FALSE, game.players=2;
}
