#ifndef SHA256_H
#define SHA256_H
#include "core.h"
typedef struct SHA256 { U32 h[8],lo,hi,used; unsigned char block[64]; } SHA256;
void sha_init(SHA256 *s);
void sha_update(SHA256 *s,const void *data,U32 len);
void sha_finish(SHA256 *s,char hex[65]);
#endif
