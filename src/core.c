#include "core.h"
void *memset(void *p,int c,__SIZE_TYPE__ n) { unsigned char *a=p; while(n--) *a++=(unsigned char)c; return p; }
void *memcpy(void *d,const void *s,__SIZE_TYPE__ n) { unsigned char *a=d; const unsigned char *b=s; while(n--) *a++=*b++; return d; }
U32 slen(const char *s) { U32 n=0; if(s) while(s[n]) ++n; return n; }
int scopy(char *d,U32 cap,const char *s) { U32 n=slen(s); if(!cap) return 0; if(n>=cap) { d[0]=0; return 0; } memcpy(d,s,n+1); return 1; }
int scat(char *d,U32 cap,const char *s) { U32 n=slen(d); if(n>=cap) return 0; return scopy(d+n,cap-n,s); }
static int lower(int c) { return c>='A'&&c<='Z'?c+32:c; }
int same(const char *a,const char *b) { while(*a&&*b) if(lower((unsigned char)*a++)!=lower((unsigned char)*b++)) return 0; return !*a&&!*b; }
int starts(const char *a,const char *b) { while(*b) if(!*a||lower((unsigned char)*a++)!=lower((unsigned char)*b++)) return 0; return 1; }
int contains(const char *a,const char *b) { while(*a) { if(starts(a,b)) return 1; ++a; } return !*b; }
char *trim(char *s) { U32 n; while(*s==' '||*s=='\t') ++s; n=slen(s); while(n&&(s[n-1]==' '||s[n-1]=='\t')) s[--n]=0; return s; }
char *dupstr(const char *s) { U32 n=slen(s)+1; char *p=mem_alloc(n); if(p) memcpy(p,s,n); return p; }
void number(U32 v,char out[16]) { char t[16]; int i=0,j=0; do { t[i++]=(char)('0'+v%10); v/=10; }while(v); while(i) out[j++]=t[--i]; out[j]=0; }
void hex32(U32 v,char out[9]) { int i; for(i=7;i>=0;--i) { out[i]="0123456789ABCDEF"[v&15]; v>>=4; } out[8]=0; }
const char *base_name(const char *s) { const char *p=s; while(*s) { if(*s=='\\'||*s=='/') p=s+1; ++s; } return p; }
int path_join(char out[PATH_CAP],const char *dir,const char *rel) { U32 n=slen(dir); if(!scopy(out,PATH_CAP,dir)) return 0; if(n&&dir[n-1]!='\\'&&dir[n-1]!='/') if(!scat(out,PATH_CAP,"\\")) return 0; return scat(out,PATH_CAP,rel); }
static int safe_component(const char *s,U32 n) { char stem[16]; U32 i=0; if(!n||n>255||s[n-1]==' '||s[n-1]=='.') return 0; if((n==1&&s[0]=='.')||(n==2&&s[0]=='.'&&s[1]=='.')) return 0; while(i<n&&s[i]!='.'&&i<15) { stem[i]=s[i]; ++i; } stem[i]=0; if(same(stem,"CON")||same(stem,"PRN")||same(stem,"AUX")||same(stem,"NUL")) return 0; if(i==4&&(starts(stem,"COM")||starts(stem,"LPT"))&&stem[3]>='1'&&stem[3]<='9') return 0; return 1; }
int safe_relative(const char *s) { const char *p=s; U32 n=0,total=slen(s); if(!total||total>=PATH_CAP) return 0; while(1) { unsigned char c=(unsigned char)*s; if(!c||c=='\\'||c=='/') { if(!safe_component(p,n)) return 0; if(!c) return 1; p=s+1; n=0; } else { if(c<32||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|'||c=='%') return 0; ++n; } ++s; } }
int csv_field(const char *s,int wanted,char *out,U32 cap) {
 int field=0,quote=0; U32 n=0; const char *start=s;
 if(!cap||wanted<0) return -1;
 out[0]=0;
 for(;;) {
  char c=*s;
  if(c=='"') { if(quote&&s[1]=='"') { if(field==wanted) { if(n+1>=cap) return -1; out[n++]='"'; } s+=2; continue; } quote=!quote; ++s; continue; }
  if((c==','&&!quote)||!c) {
   if(quote) return -1;
   if(field==wanted) { char *t; out[n]=0; t=trim(out); if(t!=out) { U32 j=0; while(t[j]) { out[j]=t[j]; ++j; } out[j]=0; } return 1; }
   if(!c) return 0;
   ++field; n=0; ++s; start=s; (void)start; continue;
  }
  if(field==wanted) { if(n+1>=cap) return -1; out[n++]=c; }
  ++s;
 }
}
/* Reflected CRC-32, four bits per lookup (64 bytes of read-only data). */
U32 crc_update(U32 crc,const void *p,U32 n) {
 static const U32 table[16]={
  0x00000000U,0x1db71064U,0x3b6e20c8U,0x26d930acU,
  0x76dc4190U,0x6b6b51f4U,0x4db26158U,0x5005713cU,
  0xedb88320U,0xf00f9344U,0xd6d6a3e8U,0xcb61b38cU,
  0x9b64c2b0U,0x86d3d2d4U,0xa00ae278U,0xbdbdf21cU
 };
 const unsigned char *bytes=p;
 while(n--) {
  crc^=*bytes++;
  crc=(crc>>4)^table[crc&15];
  crc=(crc>>4)^table[crc&15];
 }
 return crc;
}
InfSection *inf_section(Inf *inf,const char *name) { InfSection *s; if(!inf) return 0; for(s=inf->first;s;s=s->next) if(same(s->name,name)) return s; return 0; }
const char *inf_value(Inf *inf,const char *section,const char *key) { InfSection *s=inf_section(inf,section); InfLine *l; if(s) for(l=s->first;l;l=l->next) if(same(l->key,key)) return l->value; return 0; }
static InfSection *add_section(Inf *inf,const char *name) { InfSection *s=inf_section(inf,name); if(s) return s; s=mem_alloc(sizeof(*s)); if(!s) return 0; memset(s,0,sizeof(*s)); s->name=dupstr(name); if(!s->name) { mem_free(s); return 0; } if(inf->last) inf->last->next=s; else inf->first=s; inf->last=s; return s; }
static int add_line(InfSection *s,char *line) { InfLine *l; char *eq=0,*p=line,*key="",*value=line; int q=0;
 while(*p) { if(*p=='"') q=!q; if(*p=='='&&!q) { eq=p; break; } ++p; }
 if(eq) { *eq=0; key=trim(line); value=trim(eq+1); }
 l=mem_alloc(sizeof(*l)); if(!l) return 0; memset(l,0,sizeof(*l)); l->key=dupstr(key); l->value=dupstr(value);
 if(!l->key||!l->value) { mem_free(l->key); mem_free(l->value); mem_free(l); return 0; }
 if(s->last) s->last->next=l; else s->first=l; s->last=l; return 1;
}
Inf *inf_parse(const char *bytes,U32 size) {
 Inf *inf=mem_alloc(sizeof(*inf)); InfSection *current=0; char *line; U32 pos=0,used=0; int cont=0;
 if(!inf) return 0; memset(inf,0,sizeof(*inf)); line=mem_alloc(LINE_CAP); if(!line) { inf->error=1; return inf; }
 if(size>=2&&(((unsigned char)bytes[0]==255&&(unsigned char)bytes[1]==254)||((unsigned char)bytes[0]==254&&(unsigned char)bytes[1]==255))) { inf->error=2; goto done; }
 if(size>=3&&(unsigned char)bytes[0]==239&&(unsigned char)bytes[1]==187&&(unsigned char)bytes[2]==191) pos=3;
 while(pos<size) {
  U32 begin=used; int quote=0,comment=0; char *s; U32 n;
  while(pos<size&&bytes[pos]!='\r'&&bytes[pos]!='\n') {
   unsigned char c=(unsigned char)bytes[pos++];
   if(!c) { inf->error=2; goto done; }
   if(c==26&&pos==size) break;
   if(comment) continue;
   if(c==';'&&!quote) { comment=1; continue; }
   if(c=='"') quote=!quote;
   if(used+1>=LINE_CAP) { inf->error=3; goto done; }
   line[used++]=(char)c;
  }
  if(pos<size&&bytes[pos]=='\r') ++pos;
  if(pos<size&&bytes[pos]=='\n') ++pos;
  ++inf->lines;
  if(inf->lines>100000U) { inf->error=3; goto done; }
  while(used>begin&&(line[used-1]==' '||line[used-1]=='\t')) --used;
  cont=used>begin&&line[used-1]=='\\'&&!quote;
  if(cont) { --used; continue; }
  if(quote) { inf->error=4; goto done; }
  line[used]=0; s=trim(line); n=slen(s);
  if(n) {
   if(s[0]=='[') { if(n<3||s[n-1]!=']') { inf->error=4; goto done; } s[n-1]=0; s=trim(s+1); if(slen(s)>255||!*s) { inf->error=4; goto done; } current=add_section(inf,s); if(!current) { inf->error=1; goto done; } }
   else if(!current) { inf->error=4; goto done; }
   else if(!add_line(current,s)) { inf->error=1; goto done; }
  }
  used=0;
 }
 if(cont) inf->error=4;
 done: mem_free(line); return inf;
}
void inf_free(Inf *inf) { InfSection *s,*sn; if(!inf) return; for(s=inf->first;s;s=sn) { InfLine *l,*ln; sn=s->next; for(l=s->first;l;l=ln) { ln=l->next; mem_free(l->key); mem_free(l->value); mem_free(l); } mem_free(s->name); mem_free(s); } mem_free(inf); }
static int expand_depth(Inf *inf,const char *in,char *out,U32 cap,int depth) {
 U32 n=0; if(depth>8||!cap) return 0;
 while(*in) {
  if(*in=='%') { const char *end=in+1,*v; char key[256]; U32 k;
   if(in[1]=='%') { if(n+1>=cap) return 0; out[n++]='%'; in+=2; continue; }
   while(*end&&*end!='%') ++end; if(!*end) return 0; k=(U32)(end-in-1); if(!k||k>=sizeof(key)) return 0; memcpy(key,in+1,k); key[k]=0;
   v=inf_value(inf,"Strings",key); if(!v) return 0;
   /* Strip the outer quotes of a Strings value, but preserve commas. */
   { char *tmp=mem_alloc(LINE_CAP); U32 z; int ok; if(!tmp) return 0; if(!scopy(tmp,LINE_CAP,v)) { mem_free(tmp); return 0; } z=slen(tmp); if(z>=2&&tmp[0]=='"'&&tmp[z-1]=='"') { U32 i; for(i=1;i<z-1;++i) tmp[i-1]=tmp[i]; tmp[z-2]=0; } ok=expand_depth(inf,tmp,out+n,cap-n,depth+1); mem_free(tmp); if(!ok) return 0; }
   n+=slen(out+n); in=end+1;
  } else { if(n+1>=cap) return 0; out[n++]=*in++; }
 }
 out[n]=0; return 1;
}
int inf_expand(Inf *inf,const char *in,char *out,U32 cap) { if(cap) out[0]=0; return expand_depth(inf,in,out,cap,0); }
