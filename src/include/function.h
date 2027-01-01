/*********************** INIT ********************************************/

void init_screen_buffer(void);
void init_graph(void);
void init_various_graph(void);
void init_pictures(void);
uchar *read_file(char *fn);
FILE *open_file(char *fn);
int get_file_size(FILE *f);
void read_settings(void);
void save_settings(void);
void setup_hardware(void);
void load_pictures(void);
void error(char *msg, ...);
void setsound(void);
void set_paths(char *);

/*********************** LOAD/SAVE/START GAME ***************************/

void reset_game(void);
void clear_map(int background, int nx, int ny);
void relocate(objectstruct **ptr);
extern objectstruct *hit_by;
int ta_obj_disk_size(void);
int ta_obj_read(objectstruct *o, int size, FILE *f);
void ta_obj_write(objectstruct *list, objectstruct *o, FILE *f);
int check_suitable(void);
int check_startpoints(void);
void search_passwd(void);
void list_codes(void);
int load_map(char *fn, int include_objects);
int save_map(char *fn);
void write_title(void);
FILE *openmapfile(char *fn, char *ext, char *om);
FILE *read_header(char *fn, char *ext, char *om, maptype *m);
int select_tanks(char *fn);
int select_from_list(char *fn);
int select_password_from_list(char *pw);
void add_password_to_list(char *pw);
void debrief(FILE *mapfile);

/*********************** NIGHT MISSION **********************************/

void init_night_mission(void);
void write_bundle(int i, int x, int y, int d);

/*********************** MODE 13 GRAPHICS CONTROL ***********************/

void m13_add_image(int x, int y, int sx, int sy, uchar *image);
int m13_write_text(int x, int y, int col, char *string, ...);
int m13_overwrite_text(int x, int y, int col, char *string, ...);
void m13_bar(int x, int y, int nx, int ny, int color);
void m13_add_bar(int x, int y, int nx, int ny, int color);
void m13_pixel(int x, int y, int color);
void m13_xpixel(int x, int y, int color);
void message(char *msg);
void message_key(char *msg);
int read_string(char *prompt, char *str, int maxlen);
int read_address(char *prompt, char *str, int maxlen);
void view_file(FILE *f, int start, int end);
void display_picture(char *fn);

#define big_height	text_height(big_font)
#define big_length(s)	text_length(big_font, s)

/*********************** TEXT MODE CONTROL ******************************/

void get_mode(void);
void restore_mode(void);
void m3_init(void);
void m3_write_background(void);
void m3_write_shade(int x, int y, int nx, int ny);
void m3_write_window(int x, int y, int nx, int ny, int color);
void m3_write_text(int x, int y, char *msg, ...);
void m3_write_bar(int x, int y, int nx, int ny, int xor_color);
void m3_clear_screen(void);

/************************ PALETTE CONTROL *******************************/

void do_gamma_correction(void);

/*********************** PANELS *****************************************/

void write_panel(void);
void m13_write_gray_panel(void);
void m13_write_panel(void);

/*********************** GAME CONTROL ***********************************/

void game_control(void);
void write_screen(void);
void write_radar(objectstruct *o);
void modify_goal_counter(int percentage);

/*********************** DISPLAY CONTROL ********************************/

void read_palette(char *fn, PALETTE *p);
void start_fade_in(PALETTE *p);
void start_fade_out(void);
int do_fade_step(void);
void palette_effects(void);
#define set_black() set_palette(black_palette);

/*********************** BUFFER CONTROL *********************************/

void b_convert(uchar *conv, uchar *table, int size);
int b_write_text(int x, int y, int col, char *string, ...);
int b_overwrite_text(int x, int y, int col, char *string, ...);
void b_bar(int x, int y, int lx, int ly, int color);
void b_first_layer(int x, int y, uchar *layer);
void b_add_layer(int x, int y, uchar *layer);
void b_set_layer(int x, int y, uchar *layer);
void b_add_layer_l(int x, int y, uchar *layer);
void b_add_layer_x(int x, int y, uchar *layer);
void b_add_layer_y(int x, int y, uchar *layer);
void b_add_layer_xy(int x, int y, uchar *layer);
void b_add_layer_d(int x, int y, int dir, uchar **layer);
void b_add_layer_set_high(int x, int y, uchar *layer);
void b_add_shadow(int x, int y, uchar *layer);
void b_copy_picture(int x, int y, uchar *mask, uchar *source, uchar *target);
void draw_line(int x1, int y1, int x2, int y2, int color);
void draw_circle(int x, int y, int r, int color);

#define b_pixel(x,y,c)	    if ((x)>=0 && (x)<buf_x && (y)>=0 && (y)<buf_y) scr[(x)+(y)*buf_x]=(uchar)(c)

/*********************** SECONDARY BUFFER CONTROL ***********************/

void s_add_picture(int x, int y, int sx, int sy, int nx, int ny, uchar *source);
void s_write_picture(int x, int y, int sx, int sy, int nx, int ny, uchar *source);
void s_move_up(int n);
void s_move_down(int n);
void s_move_left(int n);
void s_move_right(int n);
void s_copy_buffer(void);

/*********************** DECLARATIONS FOR BULLETS ***********************/

void clear_bullets(void);
void clear_bullet_owner(objectstruct *o);
void create_bullet(objectstruct *o, int type, int x, int y, int dir, int power, int maxdist, int safety);
void control_bullets(void);
void write_bullets(void);

/*********************** HIT FUNCTIONS **********************************/

void check_obj_overlap(void);
int check_obj_collide(objectstruct *o, int x, int y);
int check_obj_hit_point(objectstruct *owner, int x, int y, int type, int power);
int check_obj_hit_radius(objectstruct *owner, int x, int y, int r, int type, int power);
int line_obj_hit_point(objectstruct *owner, int x1, int y1, int *x2, int *y2, int dir, int type, int power);
int line_obj_hit_radius(objectstruct *owner, int x1, int y1, int *x2, int *y2, int r, int type, int power);
int check_wall_hit_point(objectstruct *owner, int x, int y, int excl_layer, int type, int power);
int line_wall_hit_point(objectstruct *owner, int x1, int y1, int *x2, int *y2, int type, int power);
int check_wall_hit(objectstruct *owner, int x, int y, int excl_layer, int type, int power);
void hit_wall_big(objectstruct *owner, int x, int y, int r, int exclude_layer, int type, int power);
void hit_obj_for(objectstruct *o, int x, int y, int type, int power);
void hit_wall_for(objectstruct *owner, int x, int y, int layer, int type, int power);

/*********************** DECLARATIONS FOR OBJECTS ***********************/

objectstruct *create_object(int type, int x, int y, int h, int r);
objectstruct *nearest_target(int x, int y);
objectstruct *nearest_object(objectstruct *o, int x, int y);
void control_objects(void);
void write_objects(objectstruct *ao);
void add_object_to_list(objectstruct *o);
void remove_object_from_list(objectstruct *o);
void resort_object(objectstruct *o);
void remove_object(objectstruct *o);
void clear_objects(void);
void clear_abombs(void);

/*********************** EFFECTS ****************************************/

void clear_effects(void);
void create_effect(int x, int y, int h, int pn);
void control_effects(void);

/*********************** DECLARATIONS FOR NEW OBJECTS *******************/

void create_bonus(int x, int y);
void create_all_bonusses(void);
void deathmatch_game(void);
void deathmatch_kill(objectstruct *victim, objectstruct *by);
int num_views(void);
void create_abomb(objectstruct *owner, int x, int y, int count);
void create_mine(int x, int y, int type, int power);
void create_rocket(objectstruct *owner, int x, int y, int target_x, int target_y, int power);
void create_mortar(objectstruct *owner, int x, int y);
objectstruct *make_flag(int x, int y, int type);
objectstruct *make_product(int x, int y, int type);
objectstruct *make_turret(int x, int y, int dir, int h, int type, objectstruct *owner);
objectstruct *make_tank(objectstruct *owner, int tank_num, int x, int y, int dir, int control);
objectstruct *make_train(int x, int y, int type, objectstruct *front);
objectstruct *make_b52(int x, int y, int dir);
objectstruct *make_player(int x, int y, int type, int dir);
objectstruct *make_warp(int x, int y);
objectstruct *make_lock(int x, int y);
objectstruct *make_waypoint(int x, int y);
objectstruct *make_man(objectstruct *owner, int x, int y, int tx, int ty, int type, int power);
objectstruct *make_goal(int x, int y);
objectstruct *make_destroyer(int x, int y);
objectstruct *make_enforcer(int x, int y);
objectstruct *make_zeppelin(void);
void train_change(objectstruct *o);
void prepare_b52(objectstruct *o);
void prepare_tank(objectstruct *o);
void prepare_turret(objectstruct *o);
void prepare_train(objectstruct *o);
void prepare_mine(objectstruct *o);
void prepare_player(objectstruct *o);
void prepare_warp(objectstruct *o);
void prepare_flag(objectstruct *o);
void prepare_lock(objectstruct *o);
void prepare_goal(objectstruct *o);
void prepare_destroyer(objectstruct *o);
void prepare_enforcer(objectstruct *o);
void prepare_product(objectstruct *o);
void tanks_collide(objectstruct *o, objectstruct *p);
void tank_add_impulse(objectstruct *o, float a, int power);
void static_collide(objectstruct *o);
void blowup_mine(objectstruct *o);

/*********************** CONTROLS ***************************************/

int init_keyboard(void);
void deinit_keyboard(void);
unsigned scan_key(void);
unsigned wait_key(void);
void clear_key_buffer(void);
unsigned wait_yesno(void);
void init_joystick(void);
int detect_joystick(int j);
int read_joy_buttons(void);
void read_joystick(int j, int *x, int *y);
void read_controls(void);
void reset_controls(void);
void reset_control(int n);
void clear_controls(objectstruct *o);
void copy_controls_direct(objectstruct *o);
void copy_controls_relative(objectstruct *o);
void set_control(int n, int control, int down);
void set_control_later(int n, int control, int down);
int phone_controls(int n);
int reset_mouse(void);
int get_mouse(int *x, int *y);

/*********************** OBJECTS CONTROL ********************************/

void tank_fire(objectstruct *o, objectstruct *target);
void weapon_left(objectstruct *o);
void weapon_right(objectstruct *o);
void aim_left(objectstruct *o);
void aim_right(objectstruct *o);
void tank_write_marker(objectstruct *o);
void tank_marker_control(objectstruct *o);
void pickup_bonus(objectstruct *o, objectstruct *b);
void pickup_product(objectstruct *t, objectstruct *o);
void control_tank(objectstruct *o);
void control_computer_tank(objectstruct *o);
void clear_transp(void);
void transportation(void);

/*********************** WRITE AREA *************************************/

void set_window_size(int x, int y);
void compute_window_size(void);
void clear_layers(void);
void rewrite_block(int px, int py);
void bottom_layer(int tn, int x, int y);
void top_layer(int x, int y);

/*********************** MOTION AND HOMING ******************************/

float add_angle(float *x, float *y, int v, float a, int *count);
float add_vector(float *x, float *y, float vx, float vy, int *count);
int home(objectstruct *o, int *target_x, int *target_y, float *a);
int loc_x(int dir, int *loc);
int loc_y(int dir, int *loc);
float in2pi(float a);
float a16torad(int a);
int radtoa16(float a);
float angle(int dx, int dy);

/*********************** STATUS AND MESSAGES ****************************/

void write_status(objectstruct *o);
void create_message(objectstruct *target, char *line1, char *line2);

/*********************** RANGE CHECKING *********************************/

int overlap(objectstruct *o, uchar *t, int x, int y, int *bx, int *by);
int in_pit(int x, int y);
int in_lava(int x, int y);
int on_big_ramp(int x, int y, int xn, int yn);
int on_small_ramp(int x, int y, int xn, int yn);

#define in_radius(dx, dy, r)	((dx)*(dx)+(dy)*(dy)<(r)*(r))
#define distance(dx, dy)	sqrt((dx)*(dx)+(dy)*(dy))
#define distance2(dx, dy)	((dx)*(dx)+(dy)*(dy))
#define check(x,y)		((x)>=0 && (y)>=0 && (x)<map.sx && (y)<map.sy)

/*********************** TIMER ******************************************/

int init_game_timer(void);

#define tdone(x)    (timer>=(x))
#define tinit(x)    (timer+(x))
#define twait(x)    while ((x)>=timer) ta_idle()

/*********************** OVERLAPPING OF PICTURES ************************/

int overlap_lb(uchar *p1, int x, int y, uchar *p2);
int overlap_lt(uchar *p1, int x, int y, uchar *p2);
int overlap_rb(uchar *p1, int x, int y, uchar *p2);
int overlap_rt(uchar *p1, int x, int y, uchar *p2);

/*********************** PICTURES ***************************************/

int search_type(int type);
int get_type(int x, int y, int layer);

/*********************** PARTS ******************************************/

void clear_parts(void);
void create_parts(int type, int x, int y);
void control_parts(void);
void write_parts(void);

/*********************** ALL KIND OF FUNCTIONS **************************/

int show_fli(char *path);
void menu(menustruct *m);
int go_left_or_right(int wanted, int actual);
void protect(void *buffer, int size);
void grab_frame(void);
void arena_info(void);
int _bkground(int x, int y);

#define round(x)	    ((x)>=0? ((int)((x)+0.5)):((int)((x)-0.5)))
#define pround(x)	    ((int)((x)+0.5))
#define sqr(x)		    ((x)*(x))
#define sign(x) 	    (x)<0? -1:((x)>0? 1:0)
#define rnd(x)		    ((int)(random()%(x)))
#define orred(x,y)	    (((x)&(y))!=0)
#define bkground(x,y)	    (back[_bkground(x,y)+4*map.background])
#define max(x,y)	    ((x)>(y)? (x):(y))
#define min(x,y)	    ((x)<(y)? (x):(y))
#define store_max(x, y)     if ((y) > (x)) x = (y)
#define store_min(x, y)     if ((y) < (x)) x = (y)

/*********************** MEMORY *****************************************/

void *allocate(int size);

/*********************** SOUND ******************************************/

void init_sound_card(void);
void init_sounds(void);
void init_player(char *tune);
void create_sound_absolute(int x, int y, int sample);
#define create_sound_relative(o,s)  if (o!=NULL) create_sound_absolute(o->x, o->y, s);

/************************************************************************/
