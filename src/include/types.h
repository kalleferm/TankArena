/****************************** TURRET *************************************/

typedef struct
{ int delay, power, radius, shootat, fixed, shootwith, loc[5];
  uchar *pic[5];
} turretinfo;

/****************************** MAP ****************************************/

#pragma pack(1)

typedef struct
{ char this_mission_code[22], next_mission_code[22];
  int sx, sy, mission_text[4];
  short random_bonus;
  char background;
  char public_pwd;
  short night;
  char map_type;
  uchar map_version;
  short map_contents;
  short sizeofobj;
  char shareware;
  char __extra_char__;
  short lock;
} maptype;

typedef struct
{ short *m[3];
  char *g;
  char *b;
  char *man[2];
} mapmemtype;

typedef short *strengthtype[2][3];

#pragma pack()

/****************************** PICTURES ***********************************/

#pragma pack(1)

typedef struct
{ char name[12];
  int addr;
} indextype;

#pragma pack()

typedef struct
{ char *name;
  int night_vis;
  uchar *ptr;
} internaltype;

typedef struct
{ char *name[3];
  int str[3];
  int exptype;
  float speed;
  int linked;
  int type;
  uchar *ptr[3];
} pictureinfotype;

/****************************** EFFECTS ************************************/

typedef struct
{ char *name;
  unsigned delay;
  int night_vis;
  enum {NEXT, END} next;
  uchar *ptr;
} effectstype;

typedef struct effectctrl
{ struct effectctrl *prev, *next;
  int x, y, h, pn, done;
} effectstruct;

/****************************** TANK ***************************************/

typedef struct
{ enum {CAR, TANK, CHOPPER, PLANE} type;

  struct
  { float mass, acc, ff_0, ff_v, fs_0, fs_v, crash, lift;
    int rotation, change;
  } motion;

  struct
  { int loc[2];
    enum {MAIN_STATIC, MAIN_TURRET, MAIN_ROTATE} main_static;
    int auto_rotation;
  } turret;

  struct
  { int h, r, armor, max_fuel;
  } props;

  struct
  { int crash;
    int smoke;
    char *name;
  } general;

  struct
  { int main, flame, initial_weap;
    int num[num_weapon], speed[num_weapon], power[num_weapon];
  } weap;

  struct
  { int wave_delay;
  } computer;

  int main_gun[9], chain_gun[9], smoke[4], rocket[2], light[13];

  uchar *pic[54], *face[5];

} tankinfotype;

#pragma pack(1)

typedef struct
{ tankinfotype *tank;
  int tank_num;

  struct
  { float vx, vy, vz, fuel, ns;
    int v, dir, ldir, overlap, select, vcount, acount;
    int ndir, nldir, nfuel, boost, smoke, rotate, nhit, nh, dead;
  } motion;

  struct
  { int unused1, unused2, unused3, unused4;
    int attack_at, attack_tanks, attack_goals;
    int fire_delay, wave_delay, wave;
    int activator, active, activation_rad, stay_active;
    int crashed, crashed2;
    int target_x, target_y, new_target, target_way;
    int last_dir, last_dir_active;
  } computer;

  struct
  { int type, current;
    struct
    { int x, y;
    } point[10];
  } way;

  struct
  { int id, num, computer, good, left, right, up, down;
    int fire, shield, disable;
  } contr;

  struct
  { int count, ncount, flash, nflash;
  } invis;

  struct
  { int armor, power, pcount, icount, invun, ruin;
  } shield;

  struct
  { int w, chf, activegun, extragun, nw[num_weapon], reload;
    int nf, nws, nm, power[num_weapon];
  } weap;

  struct
  { int x, y, vx, vy, active, fired;
  } lock;

  struct
  { int nw, old, smokes, in_base, neffect, nsmoke, flags;
  } und;

  struct
  { char line[2][30];
    int count, end;
  } msg;

  struct
  { int lava_hit;
    int light_on;
    int destroy_wreck;
  } last_min;

} tankstruct;

#pragma pack()

/****************************** CONTROL ************************************/

typedef unsigned keytype[2][10];

typedef struct
{ int sensitivity;
  unsigned but[4];
  int x_min, x_mid, x_max, y_min, y_mid, y_max;
} joytype[2];

/****************************** OBJECTS ************************************/

#pragma pack(1)

typedef struct
{ int v, count, dir, armor, bomb, light, nb, nh, nv, nexp, nl;
} b52struct;

typedef struct
{ float dist;
  int v, count, target_x, target_y, angle, power, smoke;
} rocketstruct;

typedef struct
{ int count, target_x, target_y, type, bullets, dir;
  int power, select, ns, fire;
} manstruct;

typedef struct
{ enum {LIGHT_MINE, HEAVY_MINE} type;
  int active, power;
} minestruct;

typedef struct
{ int count, nuke_count, next;
} abombstruct;

typedef struct
{ int type;
} bonusstruct;

typedef struct
{ int type, dir, nd, delay, power, radius, shootat, fixed, activegun, wait;
  ushort forbid_dir;
} turretstruct;

typedef enum {RAILS_HORIZ, RAILS_VERT, RAILS_CIRCLE} railstype;

typedef struct
{ struct
  { int v, count, dir;
  } motion;

  struct
  { int armor, nsmoke, nv;
  } gen;

  struct
  { struct object *front, *rear, *turret;
    int x, y, picture;
  } info;

  struct
  { float start;
    railstype type;
    int dir, srx, sry;
  } rails;

  struct
  { railstype type;
    int dir, srx, sry;
  } end;

} trainstruct;

typedef struct
{ int type, dir, lives, laps, last_chk, num_chk;

  struct
  { short dir, x, y, passed;
  } chk[25];

  struct
  { int active;
    int nw[num_weapon];
  } weap;

} playerstruct;

typedef struct
{ int x, y;
} warpstruct;

typedef struct
{ int expl, nexpl;
} mortarstruct;

typedef struct
{ int type;
  int num;
} flagstruct;
 
typedef struct
{ int type;
  int price;
} productstruct;

typedef struct
{ int x, y;
  int lock_activate;
  int lock_target;

  int activation_range;

} lockstruct;

typedef struct
{ int r, who;
} goalstruct;

typedef struct
{ int nh, nexp, expl;
} bombstruct;

typedef struct
{
  int r;
  int immediate;
  int what;
} destroyerstruct;

typedef struct
{
  int r;
  int enf_good;
  int enf_evil;
  int weapon;
  int fire;
  int change;
  int delay;
  int done;
} enforcerstruct;

typedef struct
{
  float vx;
  int count, img, nimg;
} zeppelinstruct;

typedef struct object
{ int id;

  struct object *this_structure, *target, *owner;
  struct object *prev, *next;

  struct
  { void (*control)(struct object *o);
    void (*write)(struct object *o);
    void (*mwrite)(struct object *o, struct object *ao);
    void (*hit)(struct object *o, int power, int type);
    void (*remove)(struct object *o);
    void (*light)(struct object *o);
  } funct;

  int type, x, y, h, r, gc;
  float fx, fy, fh;

  union
  { tankstruct tk;
    turretstruct tu;
    b52struct b52;
    rocketstruct ro;
    manstruct ma;
    minestruct mi;
    abombstruct ab;
    bonusstruct bo;
    trainstruct tr;
    playerstruct pl;
    warpstruct wa;
    mortarstruct mo;
    flagstruct fl;
    productstruct pr;
    lockstruct lo;
    bombstruct bmb;
    goalstruct go;
    destroyerstruct dest;
    enforcerstruct enf;
    zeppelinstruct zep;
  } d;
} objectstruct;

#pragma pack()

/****************************** BULLETS ************************************/

typedef struct
{ int explosion, kind;
} hitinfotype;

/****************************** GENERAL ************************************/

typedef struct
{ struct object *tk[MAX_PLAYERS];
  enum {SINGLE, DUAL, DUALVC, MAP} mode;
  int flag_hunt, tn, id[MAX_PLAYERS], running, exit_game;
  int winner, gc_good, gc_bad, round, wins[2];
  int end_round, flag_no[2];
  int supermarket_mayhem, mayhem_time;
  int mayhem_cash, mayhem_products;

  /* A deathmatch is mode DUAL with more players, everybody against
     everybody */

  int deathmatch, players, kills[MAX_PLAYERS];
} gameinfo;

typedef struct
{ char *string;
  void (*funct)(void);
} menustruct;

typedef struct
{ char *string;
  void (*funct)(int n);
} textmenustruct;

/***************************************************************************/
