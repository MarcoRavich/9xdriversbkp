/* Bounded DEFLATE decoder (RFC 1951), written for CAB/MSZIP 32 KiB blocks. */
#include "advanced.h"
typedef struct Bits { const unsigned char *p; U32 size,pos,cache,nb; int error; } Bits;
typedef struct Tree { unsigned short count[16],symbol[288]; } Tree;
static U32 bits(Bits *b,U32 n) { U32 v; while(b->nb<n) { if(b->pos==b->size) { b->error=1; return 0; } b->cache|=(U32)b->p[b->pos++]<<b->nb; b->nb+=8; } v=b->cache&((1U<<n)-1); b->cache>>=n; b->nb-=n; return v; }
static int tree(Tree *t,const unsigned char *lens,U32 n,int emptyok) {
 unsigned short off[16]; U32 i; int left=1,used=0; memset(t,0,sizeof(*t));
 for(i=0;i<n;++i) { if(lens[i]>15) return 0; if(lens[i]) { ++t->count[lens[i]]; ++used; } }
 if(!used) return emptyok;
 for(i=1;i<=15;++i) { left=left*2-t->count[i]; if(left<0) return 0; }
 if(left&&!(used==1&&t->count[1]==1)) return 0;
 off[1]=0; for(i=1;i<15;++i) off[i+1]=(unsigned short)(off[i]+t->count[i]);
 for(i=0;i<n;++i) if(lens[i]) t->symbol[off[lens[i]]++]=(unsigned short)i; return 1;
}
static int symbol(Bits *b,const Tree *t) { U32 code=0,first=0,index=0,len; for(len=1;len<=15;++len) { U32 count=t->count[len]; code=(code<<1)|bits(b,1); if(b->error) return -1; if(code>=first&&code-first<count) return t->symbol[index+code-first]; index+=count; first=(first+count)<<1; } return -1; }
int inflate_raw(const unsigned char *input,U32 size,unsigned char window[32768],U32 *total,unsigned char *out,U32 expected) {
 static const unsigned short lenbase[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
 static const unsigned char lenbits[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
 static const unsigned short distbase[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
 static const unsigned char distbits[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
 static const unsigned char order[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
 Bits b; U32 produced=0,final=0,blocks=0; Tree lt,dt,ct; unsigned char lengths[320];
 if(expected>32768||size>38912||*total>0x7fffffffU-expected) return 0;
 memset(&b,0,sizeof(b)); b.p=input; b.size=size;
 while(!final) {
  U32 type,i,nlit,ndist; if(g.cancel||++blocks>32768) return 0; final=bits(&b,1); type=bits(&b,2); if(b.error) return 0;
  if(type==0) {
   U32 n,complement; b.cache=0; b.nb=0; n=bits(&b,16); complement=bits(&b,16); if(b.error||(n^complement)!=65535||n>expected-produced) return 0;
   for(i=0;i<n;++i) { unsigned char c=(unsigned char)bits(&b,8); if(b.error) return 0; window[(*total)++&32767]=c; out[produced++]=c; } continue;
  }
  if(type==1) {
   for(i=0;i<288;++i) lengths[i]=(unsigned char)(i<=143?8:i<=255?9:i<=279?7:8); if(!tree(&lt,lengths,288,0)) return 0;
   for(i=0;i<32;++i) lengths[i]=5; if(!tree(&dt,lengths,32,0)) return 0;
  } else if(type==2) {
   U32 ncode; nlit=bits(&b,5)+257; ndist=bits(&b,5)+1; ncode=bits(&b,4)+4;
   if(b.error||nlit>286||ndist>32) return 0; memset(lengths,0,19);
   for(i=0;i<ncode;++i) lengths[order[i]]=(unsigned char)bits(&b,3);
   if(b.error||!tree(&ct,lengths,19,0)) return 0;
   for(i=0;i<nlit+ndist;) {
    int v=symbol(&b,&ct); U32 repeat; unsigned char value;
    if(v<0) return 0; if(v<16) { lengths[i++]=(unsigned char)v; continue; }
    if(v==16) { if(!i) return 0; repeat=bits(&b,2)+3; value=lengths[i-1]; }
    else if(v==17) { repeat=bits(&b,3)+3; value=0; }
    else if(v==18) { repeat=bits(&b,7)+11; value=0; } else return 0;
    if(b.error||repeat>nlit+ndist-i) return 0; while(repeat--) lengths[i++]=value;
   }
   if(!lengths[256]||!tree(&lt,lengths,nlit,0)||!tree(&dt,lengths+nlit,ndist,1)) return 0;
  } else return 0;
  for(;;) {
   int v=symbol(&b,&lt); if(v<0) return 0;
   if(v<256) { if(produced==expected) return 0; window[(*total)++&32767]=(unsigned char)v; out[produced++]=(unsigned char)v; }
   else if(v==256) break;
   else {
    U32 length,distance; int d; if(v>285) return 0; v-=257; length=lenbase[v]+bits(&b,lenbits[v]); d=symbol(&b,&dt); if(d<0||d>=30) return 0; distance=distbase[d]+bits(&b,distbits[d]);
    if(b.error||distance>*total||distance>32768||length>expected-produced) return 0;
    for(i=0;i<length;++i) { unsigned char c=window[(*total-distance)&32767]; window[(*total)++&32767]=c; out[produced++]=c; }
   }
  }
 }
 return !b.error&&produced==expected&&b.pos==b.size;
}
