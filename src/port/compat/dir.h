/* Replacement for the DJGPP <dir.h> directory search. */
#ifndef TA_DIR_H
#define TA_DIR_H

struct ffblk
{
  char ff_name[64];
  void *ta_dir;
  char ta_path[128];
  char ta_ext[16];
};

int findfirst(const char *mask, struct ffblk *ff, int attrib);
int findnext(struct ffblk *ff);

#endif
