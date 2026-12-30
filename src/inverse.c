#include "trap.h"
#include "street.h"
/* The table of depths of street.c. In a file of its own because the assembler wants
 * code and variables of one file to stay below 32 KB together. FARTHEST entries. */
extern CityI16 streetInverse[1280];
CityI16 streetInverse[1280];
extern Trap streetTrap;
Trap streetTrap;
extern CityU32 streetRoom[STREET_ROOM];
CityU32 streetRoom[STREET_ROOM];
