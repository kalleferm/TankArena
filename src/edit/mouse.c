/* Low level functions for mouse control */

#include <tank.h>
#include <dpmi.h>

int reset_mouse(void)
{ __dpmi_regs regs;

  regs.x.ax=0x0000;
  __dpmi_int(0x33, &regs);

  return(regs.x.ax);
}

int get_mouse(int *x, int *y)
{ __dpmi_regs regs;

  regs.x.ax=0x0003;
  __dpmi_int(0x33, &regs);

  *x=regs.x.cx>>1;
  *y=regs.x.dx;

  return(regs.x.bx);
}

