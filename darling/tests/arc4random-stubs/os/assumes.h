/* host stand-in for arc4random-ccrng-errors.c */
#include <stdlib.h>
#define os_crash(...) abort()
