/* A table of art.c, which would lie too far from street.c there. */
#include "art.h"
/* Four shelves in a page of 160 x 160: 54 51 48, 45 42 39 27, 36 33 30 24 21, 18 15 12 9. */
static const ArtPlace place[ART_SIZES]={ {7,154},{0,154},{45,136},{33,136},{18,136},{0,136},{123,99},{99,99},{126,54},{69,99},{36,99},{0,99},
    {87,54},{45,54},{0,54},{105,0},{54,0},{0,0} };
ArtPlace ArtTree(CityU16 size) { return place[size]; }
