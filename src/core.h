#ifndef CORE_H
#define CORE_H
#define PATH_CAP 260
#define LINE_CAP 4096
#define FIELD_CAP 512
typedef unsigned int U32;
void *mem_alloc(U32 size);
void mem_free(void *p);
void *memset(void *p,int c,__SIZE_TYPE__ n);
void *memcpy(void *d,const void *s,__SIZE_TYPE__ n);
U32 slen(const char *s);
int scopy(char *d,U32 cap,const char *s);
int scat(char *d,U32 cap,const char *s);
int same(const char *a,const char *b);
int starts(const char *a,const char *prefix);
int contains(const char *a,const char *b);
char *trim(char *s);
char *dupstr(const char *s);
void number(U32 v,char out[16]);
void hex32(U32 v,char out[9]);
const char *base_name(const char *s);
int path_join(char out[PATH_CAP],const char *dir,const char *rel);
int safe_relative(const char *s);
int csv_field(const char *s,int n,char *out,U32 cap);
U32 crc_update(U32 crc,const void *p,U32 n);
typedef struct InfLine { char *key,*value; struct InfLine *next; } InfLine;
typedef struct InfSection { char *name; InfLine *first,*last; struct InfSection *next; } InfSection;
typedef struct Inf { InfSection *first,*last; int error; U32 lines; } Inf;
/* error: 1 allocation, 2 encoding/NUL, 3 line too long, 4 malformed syntax. */
Inf *inf_parse(const char *bytes,U32 size);
void inf_free(Inf *inf);
InfSection *inf_section(Inf *inf,const char *name);
const char *inf_value(Inf *inf,const char *section,const char *key);
int inf_expand(Inf *inf,const char *in,char *out,U32 cap);
#endif
