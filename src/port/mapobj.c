/* Tank Arena SDL3 port: objects in map files.

   The original wrote its objects to the map files as a plain copy of the
   memory of a 32 bit program, including the pointers. To keep the maps
   usable everywhere, the objects are stored in exactly that 32 bit layout
   and converted when they are read or written.

   A pointer to another object is stored as a 32 bit number that is equal
   to the "this_structure" number of that object. When reading, such a
   number is put in the pointer as it is, relocate() in mapfiles.c changes
   it to a real pointer later. When writing, the number is the position of
   the object in the object list.

   32 bit layout of an object:

     0	id
     4	this_structure, target, owner, prev, next
    24	the six functions
    48	type, x, y, h, r, gc
    72	fx, fy, fh
    84	the union with the data for the type of object

   Only the tank (pointer to its tank type) and the train (pointers to
   the wagons and the turret) have pointers in the union.
*/

#include <tank.h>
#include <stddef.h>

#define DISK_HEADER	84
#define DISK_POINTER	4
#define TRAIN_START	24	/* motion and gen, before the pointers */

static unsigned rd32(const unsigned char *p)
{
  return(p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24));
}

static void wr32(unsigned char *p, unsigned v)
{
  p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24;
}

static objectstruct *to_pointer(const unsigned char *p)
{
  return((objectstruct *)(uintptr_t)rd32(p));
}

/* The size of an object in a map file: the size the union had in the
   original, the tank is the largest.
*/

int ta_obj_disk_size(void)
{
  return(DISK_HEADER + sizeof(tankstruct) - sizeof(void *) + DISK_POINTER);
}

/* Read an object of size bytes (older maps have smaller objects) */

int ta_obj_read(objectstruct *o, int size, FILE *f)
{
  unsigned char *disk, *u;
  int n, max, type;

  if (size < DISK_HEADER || size > 65536)
    return(0);

  disk = allocate(size);
  memset(disk, 0, size);

  n = fread(disk, size, 1, f);

  memset(o, 0, sizeof(objectstruct));

  o->id = rd32(disk);
  o->this_structure = to_pointer(disk + 4);
  o->target = to_pointer(disk + 8);
  o->owner = to_pointer(disk + 12);

  memcpy(&o->type, disk + 48, 24);
  memcpy(&o->fx, disk + 72, 12);

  type = o->type;
  u = disk + DISK_HEADER;
  size -= DISK_HEADER;

  if (type == TANK_TYPE)
  {
    max = sizeof(tankstruct) - sizeof(void *);
    size -= DISK_POINTER;

    if (size > 0)
      memcpy((char *)&o->d.tk + sizeof(void *), u + DISK_POINTER, size < max? size:max);
  }
  else if (type == TRAIN_TYPE || type == WAGON_TYPE)
  {
    if (size >= TRAIN_START + 3 * DISK_POINTER)
    {
      memcpy(&o->d.tr, u, TRAIN_START);

      o->d.tr.info.front = to_pointer(u + TRAIN_START);
      o->d.tr.info.rear = to_pointer(u + TRAIN_START + 4);
      o->d.tr.info.turret = to_pointer(u + TRAIN_START + 8);

      max = sizeof(trainstruct) - offsetof(trainstruct, info.x);
      size -= TRAIN_START + 3 * DISK_POINTER;

      memcpy(&o->d.tr.info.x, u + TRAIN_START + 3 * DISK_POINTER, size < max? size:max);
    }
  }
  else
  {
    max = sizeof(o->d);

    memcpy(&o->d, u, size < max? size:max);
  }

  free(disk);

  return(n);
}

static unsigned number(objectstruct *list, objectstruct *o)
{
  unsigned n;

  if (o != NULL)
    for (n = 1; list != NULL; list = list->next, n++)
      if (list == o)
	return(n);

  return(0);
}

/* Write an object, list is the start of the object list */

void ta_obj_write(objectstruct *list, objectstruct *o, FILE *f)
{
  int size = ta_obj_disk_size(), n;
  unsigned char *disk, *u;

  disk = allocate(size);
  memset(disk, 0, size);

  wr32(disk, o->id);
  wr32(disk + 4, number(list, o));
  wr32(disk + 8, number(list, o->target));
  wr32(disk + 12, number(list, o->owner));

  memcpy(disk + 48, &o->type, 24);
  memcpy(disk + 72, &o->fx, 12);

  u = disk + DISK_HEADER;

  if (o->type == TANK_TYPE)
    memcpy(u + DISK_POINTER, (char *)&o->d.tk + sizeof(void *), sizeof(tankstruct) - sizeof(void *));

  else if (o->type == TRAIN_TYPE || o->type == WAGON_TYPE)
  {
    memcpy(u, &o->d.tr, TRAIN_START);

    wr32(u + TRAIN_START, number(list, o->d.tr.info.front));
    wr32(u + TRAIN_START + 4, number(list, o->d.tr.info.rear));
    wr32(u + TRAIN_START + 8, number(list, o->d.tr.info.turret));

    memcpy(u + TRAIN_START + 3 * DISK_POINTER, &o->d.tr.info.x, sizeof(trainstruct) - offsetof(trainstruct, info.x));
  }
  else
  {
    /* The other types have no pointers and are smaller than the tank */

    n = size - DISK_HEADER;
    if (n > (int)sizeof(o->d)) n = sizeof(o->d);

    switch (o->type)
    {
      case TURRET_TYPE: n = sizeof(turretstruct); break;
      case B52_TYPE:	n = sizeof(b52struct); break;
      case MINE_TYPE:	n = sizeof(minestruct); break;
      case PLAYER_TYPE: n = sizeof(playerstruct); break;
      case WARP_TYPE:	n = sizeof(warpstruct); break;
      case FLAG_TYPE:	n = sizeof(flagstruct); break;
      case LOCK_TYPE:	n = sizeof(lockstruct); break;
      case GOAL_TYPE:	n = sizeof(goalstruct); break;
      case DESTROYER_TYPE: n = sizeof(destroyerstruct); break;
      case ENFORCER_TYPE:  n = sizeof(enforcerstruct); break;
      case PRODUCT_TYPE:   n = sizeof(productstruct); break;
    }

    if (n > size - DISK_HEADER) n = size - DISK_HEADER;

    memcpy(u, &o->d, n);
  }

  fwrite(disk, size, 1, f);

  free(disk);
}
