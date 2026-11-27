#include "obj_index.h"
#include <errno.h>
#include <stdlib.h>

bool obj_index(const char *text,size_t count,size_t *out) {
    char *end;
    errno=0;
    long raw=strtol(text,&end,10);
    if (errno || end==text || (*end!='\0' && *end!='/') || raw==0) return false;
    long index=raw<0 ? (long)count+raw : raw-1;
    if (index<0 || (size_t)index>=count) return false;
    *out=(size_t)index;
    return true;
}
