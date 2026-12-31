/* DOS header, not needed in the SDL port. On Windows the compiler has a
   header with this name that its other headers need.
*/

#ifdef _WIN32
#include_next <io.h>
#endif
