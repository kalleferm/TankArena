/* DOS header, not needed in the SDL port. On Windows the compiler has a
   header with this name.
*/

#ifdef _WIN32
#include_next <conio.h>
#endif
