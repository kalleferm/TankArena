/* Everything related with the keyboard/joystick and movement of tanks. */

#include <tank.h>

#define tnk o->d.tk

#define x_min          joy[i].x_min
#define x_mid          joy[i].x_mid
#define x_max          joy[i].x_max
#define y_min          joy[i].y_min
#define y_mid          joy[i].y_mid
#define y_max          joy[i].y_max
#define sensi          joy[i].sensitivity
#define but_pressed(n) (joy[i].but[n]!=0 && (k&joy[i].but[n])==joy[i].but[n])

typedef struct
{ char fire, shield;
} buttonstatus[MAX_PLAYERS];

typedef struct
{ char up, down, left, right;
  char aim_left, aim_right, weapon_left, weapon_right;
} keystatus[MAX_PLAYERS];

typedef struct
{ int x, y;
  char aim, weapon;
} joystatus[MAX_PLAYERS];

extern int gamcor;

/* Default keys. Player 1: K , M . to drive, Z to fire, X C to aim, S D to
   select a weapon and A for the shield. Player 2 (also used in the one
   player game) had the numeric keypad and the keys above the arrows in
   the original. Many keyboards don't have those anymore, so this is now:
   arrows to drive, right shift to fire, [ ] to aim, ; ' to select a
   weapon and enter for the shield. The setup (-SETUP) changes the keys.
*/

keytype keys={{0x0025, 0x0033, 0x0032, 0x0034, 0x002c, 0x002d, 0x002e, 0x001f, 0x0020, 0x001e},
	      {0xe048, 0xe050, 0xe04b, 0xe04d, 0x0036, 0x001a, 0x001b, 0x0027, 0x0028, 0x001c}};

joytype joy={{50, {1, 2, 4, 8}},
	     {50, {1, 2, 4, 8}}};

int key_or_joy[2]={0, 0}, rel_or_dir[2]={0, 0}, id_select=1;
extern int grab, grab_no;

static keystatus ks;
static joystatus js;
static buttonstatus bs;

/* A player with a phone as controller steers with the stick on the phone.
   It is handled like a joystick in direct mode: the tank drives in the
   direction of the stick.
*/

static int phone[MAX_PLAYERS];

/* Only the first two players can have a joystick or a phone, the others
   are players of an online deathmatch */

#define use_keys(i)    ((i)>=2 || (key_or_joy[i]==CONTR_KEY && !phone[i]))

int phone_controls(int n)
{ return(n>=0 && n<2 && phone[n]);
}

/* The joysticks of the PC game port had to be calibrated by hand. The
   joysticks SDL gives us always have the same range, so the values are
   filled in here. A player without a joystick gets the keyboard.
*/

void init_joystick(void)
{ int i;

  for (i=0; i<2; i++)
   if (key_or_joy[i]==CONTR_JOY)
   { if (detect_joystick(i^1))
     { x_min=0, x_mid=32768, x_max=65535;
       y_min=0, y_mid=32768, y_max=65535;
     }
     else
     { printf("Joystick for player %d not detected, using the keyboard.\n", i+1);
       key_or_joy[i]=CONTR_KEY;
     }
   }
}

void reset_control(int n)
{ bs[n].fire=0;
  bs[n].shield=0;

  ks[n].left=0;
  ks[n].right=0;
  ks[n].up=0;
  ks[n].down=0;

  ks[n].aim_left=0;
  ks[n].aim_right=0;
  ks[n].weapon_left=0;
  ks[n].weapon_right=0;

  js[n].x=0;
  js[n].y=0;

  js[n].aim=0;
  js[n].weapon=0;
}

/* A control (PLAYER_UP .. PLAYER_SHIELD) of player n is pressed or
   released. 0x01 says it is down, 0x10 that it was pressed in this round
   of the game, so a short tap is not missed.
*/

void set_control(int n, int control, int down)
{ char *c;

  if (n<0 || n>=MAX_PLAYERS)
   return;

  switch(control)
  { case PLAYER_UP:	      c=&ks[n].up; break;
    case PLAYER_DOWN:	      c=&ks[n].down; break;
    case PLAYER_LEFT:	      c=&ks[n].left; break;
    case PLAYER_RIGHT:	      c=&ks[n].right; break;
    case PLAYER_FIRE:	      c=&bs[n].fire; break;
    case PLAYER_AIM_LEFT:     c=&ks[n].aim_left; break;
    case PLAYER_AIM_RIGHT:    c=&ks[n].aim_right; break;
    case PLAYER_WEAPON_LEFT:  c=&ks[n].weapon_left; break;
    case PLAYER_WEAPON_RIGHT: c=&ks[n].weapon_right; break;
    case PLAYER_SHIELD:       c=&bs[n].shield; break;
    default:		      return;
  }

  if (down)
   *c=0x11;
   else *c&=0x10;
}

/* Controls that come in over the network are kept until the game reads
   the controls, like the keys in the keyboard buffer. Otherwise a tap
   that arrives in between is gone before the game has seen it.
*/

#define MAX_LATER 256

static struct
{ char n, control, down;
} later[MAX_LATER];

static int num_later=0;

void set_control_later(int n, int control, int down)
{ if (num_later<MAX_LATER)
  { later[num_later].n=n;
    later[num_later].control=control;
    later[num_later].down=down;
    num_later++;
  }
}

/* The player that plays with a set of keys. In a deathmatch this computer
   has one player, the first, and it plays with the keys of player 2 (as in
   the one player game).
*/

static int player_of_keys(int i)
{ if (game.deathmatch)
   return(i==1? 0:-1);

  return(i);
}

void reset_controls(void)
{ int i;

  for (i=0; i<MAX_PLAYERS; i++)
    reset_control(i);
}

void read_controls(void)
{ objectstruct *o;
  char str[20];
  unsigned k;
  int x, y;
  int i;

  for (i=0; i<MAX_PLAYERS; i++)
  { ks[i].left&=0x01;
    ks[i].right&=0x01;
    ks[i].up&=0x01;
    ks[i].down&=0x01;

    bs[i].fire&=0x01;
    bs[i].shield&=0x01;

    ks[i].aim_left&=0x01;
    ks[i].aim_right&=0x01;
    ks[i].weapon_left&=0x01;
    ks[i].weapon_right&=0x01;

    js[i].aim=0;
    js[i].weapon=0;
  }

  for (i=0; i<2; i++)
   if ((phone[i]=ta_phone_stick(i, &x, &y)))
   { js[i].x=x;
     js[i].y=y;

     /* any real movement of the stick counts, whatever the sensitivity */

     if (!in_radius(x, y, 30))
     { float l=distance(x, y);

       js[i].x=x*100/l;
       js[i].y=y*100/l;
     }
     else js[i].x=0, js[i].y=0;
   }

  for (i=0; i<2; i++)
   if (key_or_joy[i]==CONTR_JOY && !phone[i])
   { read_joystick(i^1, &x, &y);

     if (x<x_mid)
      js[i].x=(x-x_mid)*100/(x_mid-x_min);
      else js[i].x=(x-x_mid)*100/(x_max-x_mid);

     if (y<y_mid)
      js[i].y=(y-y_mid)*100/(y_mid-y_min);
      else js[i].y=(y-y_mid)*100/(y_max-y_mid);

     k=read_joy_buttons();

     if (but_pressed(2)) js[i].weapon=1;
     if (but_pressed(1)) js[i].aim=1;

     if (but_pressed(3)) bs[i].shield|=0x10;
     if (but_pressed(0) && js[i].weapon==0) bs[i].fire|=0x10;
   }

  for (k=scan_key(); k!=0xffff; k=scan_key())
  { if (game.mode==DUALVC)
    { if (k==RKEY_LALT || k==RKEY_RALT)
       id_select=0;

      if (k==(RKEY_LALT+0x80) || k==(RKEY_RALT+0x80))
       id_select=1;
    }

    if (k==RKEY_ESC)
     game.exit_game=TRUE;

    else if (k==RKEY_PRTSCRN)
     grab=TRUE;

    else if (k==RKEY_F11)
    { gamcor++;
      if (gamcor>3) gamcor=-3;

      sprintf(str, "LEVEL %d", gamcor);
      create_message(game.tk[0], "GAMMA CORRECTION", str);

      do_gamma_correction();
    }

    else if (k==RKEY_PLUS)
    { if (win_size>0)
      {
	win_size--;
	compute_window_size();
	clear_layers();
	write_panel();
      }
    }

    else if (k==RKEY_MIN)
    { if (win_size<5)
      {
	win_size++;
	compute_window_size();
	clear_layers();
	write_panel();
      }
    }

    else if (k==RKEY_F12)
      show_radar = !show_radar;

    else if (k==RKEY_P)
    { game_pause=1;

      wait_key();

      game_pause=0;

      reset_controls();
    }

    else if (k>=RKEY_F1 && k<=RKEY_F10 && game.mode!=DUAL)
    { i=k-RKEY_F1+1;

      /* search for tank with id: i */

      switch (game.mode)
      { case SINGLE:
	 game.id[0]=i;
	 game.tk[0]=NULL;

	 for (o=obj; o!=NULL; o=o->next)
	  if (o->type==TANK_TYPE && tnk.contr.id==i)
	   game.tk[0]=o;

	 break;

	default:
	 if (game.id[id_select^1]!=i)
	 { game.id[id_select]=i;
	   game.tk[id_select]=NULL;
	
	   for (o=obj; o!=NULL; o=o->next)
	    if (o->type==TANK_TYPE && tnk.contr.id==i)
	    { game.tk[id_select]=o;
	      tnk.contr.num=id_select;
	    }
	  }
	  break;
      }
    }

    else
    { /* a key of one of the players, pressed or released */

      for (i=0; i<2; i++)
       for (x=PLAYER_UP; x<=PLAYER_SHIELD; x++)
	if ((k&0xff7f)==keys[i][x])
	{ set_control(player_of_keys(i), x, (k&0x80)==0);
	  break;
	}
    }
  }

  /* the controls of the players of an online deathmatch */

  for (i=0; i<num_later; i++)
   set_control(later[i].n, later[i].control, later[i].down);

  num_later=0;
}

void clear_controls(objectstruct *o)
{ tnk.contr.up=0;
  tnk.contr.down=0;
  tnk.contr.left=0;
  tnk.contr.right=0;

  tnk.contr.fire=0;
  tnk.contr.shield=0;
}

int go_left_or_right(int wanted, int actual)
{ if (wanted==actual) return(0);

  return (((actual-wanted)&15)<8? -1:1);
}

void copy_controls_direct(objectstruct *o)
{ int i=tnk.contr.num, x, y, ax, ay;

  tnk.contr.down=0;
  tnk.contr.left=0;
  tnk.contr.right=0;

  tnk.contr.fire=bs[i].fire;
  tnk.contr.shield=bs[i].shield;

  if (ks[i].weapon_left!=0)
   weapon_left(o);

  if (ks[i].weapon_right!=0)
   weapon_right(o);

  if (use_keys(i))
  { y=ks[i].up!=0? -100:(ks[i].down!=0? 100:0);
    x=ks[i].right!=0? 100:(ks[i].left!=0? -100:0);
  }
  else
  { x=js[i].x;
    y=js[i].y;

    if (js[i].weapon!=0)
    { if (x<-sensi)
       weapon_left(o);

      if (x>sensi)
       weapon_right(o);

      return;
    }
  }

  /* The second stick of a phone turns the turret to where it points,
     while the tank can drive on */

  if (phone[i] && ta_phone_aim(i, &ax, &ay) && !in_radius(ax, ay, 30))
   switch(go_left_or_right(radtoa16(angle(ax, ay)), tnk.motion.ldir))
   { case -1:
      aim_left(o);
      break;

     case 1:
      aim_right(o);
      break;
   }

  if (ks[i].aim_left!=0 || ks[i].aim_right!=0 || js[i].aim!=0)
  { if (!in_radius(x, y, sensi))
     switch(go_left_or_right(radtoa16(angle(x, y)), tnk.motion.ldir))
     { case -1:
	aim_left(o);
        break;

       case 1:
	aim_right(o);
        break;
     }
  }

  else if (!in_radius(x, y, sensi))
  { switch(go_left_or_right(radtoa16(angle(x, y)), tnk.motion.dir))
    { case -1:
       tnk.contr.left=1;
       break;

      case 1:
       tnk.contr.right=1;
       break;
    }

    tnk.contr.up=1;
  }

  else tnk.contr.up=0;
}

void copy_controls_relative(objectstruct *o)
{ int i=tnk.contr.num;

  tnk.contr.left=0;
  tnk.contr.right=0;
  tnk.contr.up=0;
  tnk.contr.down=0;

  tnk.contr.fire=bs[i].fire;
  tnk.contr.shield=bs[i].shield;

  if (ks[i].aim_left!=0)
   aim_left(o);

  if (ks[i].aim_right!=0)
   aim_right(o);

  if (ks[i].weapon_left!=0)
   weapon_left(o);

  if (ks[i].weapon_right!=0)
   weapon_right(o);

  if (use_keys(i))
  { tnk.contr.up=ks[i].up;
    tnk.contr.down=ks[i].down;

    tnk.contr.left=ks[i].left;
    tnk.contr.right=ks[i].right;
  }
  else
  { if (js[i].y<-sensi) tnk.contr.up=1;
    if (js[i].y>sensi) tnk.contr.down=1;

    if (js[i].weapon!=0)
    { if (js[i].x<-sensi)
       weapon_left(o);

      if (js[i].x>sensi)
       weapon_right(o);
    }

    else if (js[i].aim!=0)
    { if (js[i].x<-sensi)
       aim_left(o);

      if (js[i].x>sensi)
       aim_right(o);
    }

    else
    { if (js[i].x<-sensi) tnk.contr.left=1;
      if (js[i].x>sensi) tnk.contr.right=1;
    }
  }
}
