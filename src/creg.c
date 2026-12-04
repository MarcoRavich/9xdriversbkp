/* Read-only CREG 1.0 reader, independently implemented from the libcreg format
   specification (reference URL in FONTI.TXT). No RegLoadKey or registry writes. */
#include "advanced.h"
#define CREG_LIMIT (32U*1024U*1024U)
#define CREG_KEYS 60000U
typedef struct NameEntry { struct NameEntry *next,*all; U32 id,offset,size; } NameEntry;
typedef struct CregKey { struct CregKey *child,*last,*next,*all,*hashnext,*parent; U32 raw,size,offset; char name[256]; } CregKey;
typedef struct Creg { unsigned char *data,*visited; U32 size,nav_size,count,budget; NameEntry *names[2048],*allnames; CregKey *root,*all,*nodehash[2048]; } Creg;
static Creg *cr;
static U32 u16(const unsigned char *p) { return p[0]|((U32)p[1]<<8); }
static U32 u32(const unsigned char *p) { return u16(p)|(u16(p+2)<<16); }
static int range(U32 offset,U32 length,U32 bound) { return offset<=bound&&length<=bound-offset; }
static int bytes_name(const unsigned char *p,U32 n,char *out,U32 cap) { U32 i; if(n>=cap) return 0; for(i=0;i<n;++i) { if(!p[i]||p[i]<32) return 0; out[i]=(char)p[i]; } out[n]=0; return 1; }
static NameEntry *nameentry(U32 id) { NameEntry *e; for(e=cr->names[(id^(id>>16))&2047];e;e=e->next) { if(!cr->budget) return 0; --cr->budget; if(e->id==id) return e; } return 0; }
static int validate_values(U32 off,U32 len) {
 unsigned char *p=cr->data+off; U32 pos=20+u16(p+12),n=u16(p+14),i;
 if(!range(20,u16(p+12),len)) return 0;
 for(i=0;i<n;++i) { U32 ns,ds; if(!range(pos,12,len)) return 0; ns=u16(p+pos+8); ds=u16(p+pos+10); if(!range(pos+12,ns+ds,len)) return 0; pos+=12+ns+ds; }
 return 1;
}
static int read_blocks(U32 offset,U32 number) {
 U32 b,entries=0; for(b=0;b<number;++b) {
  unsigned char *p; U32 size,unused,index,end,pos;
  if(!range(offset,32,cr->size)) return 0; p=cr->data+offset;
  if(p[0]!='R'||p[1]!='G'||p[2]!='D'||p[3]!='B') return 0;
  size=u32(p+4); unused=u32(p+8); index=u16(p+14);
  if(size<32||!range(offset,size,cr->size)||unused>size-32) return 0;
  end=size-unused; pos=32;
  while(pos<end) {
   U32 len,id; NameEntry *e; if(!range(pos,20,end)) return 0; len=u32(p+pos); if(len<20||!range(pos,len,end)) return 0;
   if(u16(p+pos+4)!=0xffff) {
    char name[256]; if(++entries>CREG_KEYS||!validate_values(offset+pos,len)||!bytes_name(p+pos+20,u16(p+pos+12),name,sizeof(name))) return 0;
    id=(index<<16)|u16(p+pos+4); if(nameentry(id)) return 0; if(!cr->budget) return 0;
    e=mem_alloc(sizeof(*e)); if(!e) return 0; e->id=id; e->offset=offset+pos; e->size=len;
    e->next=cr->names[(id^(id>>16))&2047]; cr->names[(id^(id>>16))&2047]=e; e->all=cr->allnames; cr->allnames=e;
   }
   pos+=len;
  }
  offset+=size;
 }
 return 1;
}
static int nav_tree(U32 offset,CregKey *parent,int depth) {
 while(offset!=0xffffffffU&&offset!=0) {
  unsigned char *p; U32 id,h,next,child; CregKey *k,*existing; NameEntry *entry;
  if(g.cancel||depth>128||cr->count>=CREG_KEYS||offset<32||!range(offset,28,cr->nav_size)||!cr->budget) return 0; --cr->budget;
  if(cr->visited[offset>>3]&(1U<<(offset&7))) return 0; cr->visited[offset>>3]|=(unsigned char)(1U<<(offset&7));
  p=cr->data+32+offset; id=u32(p+24); next=u32(p+20); child=u32(p+16);
  if(parent&&u32(p+12)!=parent->offset) return 0;
  entry=nameentry(id); if(!entry) { if(parent||id!=0xffffffffU) return 0; }
  k=mem_alloc(sizeof(*k)); if(!k) return 0; ++cr->count; k->offset=offset; k->parent=parent; k->all=cr->all; cr->all=k;
  if(entry) { unsigned char *raw=cr->data+entry->offset; k->raw=entry->offset; k->size=entry->size; if(!bytes_name(raw+20,u16(raw+12),k->name,sizeof(k->name))) return 0; }
  h=(name_hash(k->name)^((parent?parent->offset:0)*16777619U))&2047U;
  for(existing=cr->nodehash[h];existing;existing=existing->hashnext) { if(!cr->budget) return 0; --cr->budget; if(existing->parent==parent&&same(existing->name,k->name)) return 0; }
  k->hashnext=cr->nodehash[h]; cr->nodehash[h]=k;
  if(parent) { if(parent->last) parent->last->next=k; else parent->child=k; parent->last=k; }
  else { if(cr->root) return 0; cr->root=k; }
  if(child!=0xffffffffU&&child&&!nav_tree(child,k,depth+1)) return 0;
  if(!parent) { /* root's self-reference is not a sibling list */ if(next!=0xffffffffU&&next!=0&&next!=offset) return 0; return 1; }
  offset=next;
 }
 return 1;
}
void offline_close(void) {
 if(cr) { NameEntry *e=cr->allnames; CregKey *k=cr->all; while(e) { NameEntry *n=e->all; mem_free(e); e=n; } while(k) { CregKey *n=k->all; mem_free(k); k=n; } mem_free(cr->visited); mem_free(cr->data); mem_free(cr); cr=0; }
 g.offline=0;
}
int offline_open(const char *file) {
 unsigned char *p; U32 blocks,offset,root; HKEY h;
 offline_close(); cr=mem_alloc(sizeof(*cr)); if(!cr) return 0; cr->budget=4000000U;
 if(!read_bytes(file,&cr->data,&cr->size,CREG_LIMIT)||cr->size<92) goto bad;
 p=cr->data;
 if(p[0]!='C'||p[1]!='R'||p[2]!='E'||p[3]!='G'||u16(p+4)!=0||u16(p+6)!=1) goto bad;
 offset=u32(p+8); blocks=u16(p+16); if(!blocks||blocks>4096) goto bad;
 if(p[32]!='R'||p[33]!='G'||p[34]!='K'||p[35]!='N') goto bad;
 cr->nav_size=u32(p+36); root=u32(p+40);
 if(cr->nav_size<60||!range(32,cr->nav_size,cr->size)||offset<32+cr->nav_size) goto bad;
 cr->visited=mem_alloc((cr->nav_size+7)/8); if(!cr->visited||!read_blocks(offset,blocks)||!nav_tree(root,0,0)||!cr->root) goto bad;
 g.offline=1; scopy(g.original_windows,sizeof(g.original_windows),opt.original);
 if(!*g.original_windows&&reg_open(HKEY_LOCAL_MACHINE,"Software\\Microsoft\\Windows\\CurrentVersion",0,KEY_READ,&h)==ERROR_SUCCESS) {
  read_registry(h,"SystemRoot",g.original_windows,sizeof(g.original_windows)); reg_close(h);
 }
 if(!*g.original_windows&&reg_open(HKEY_LOCAL_MACHINE,"Software\\Microsoft\\Windows\\CurrentVersion\\Setup",0,KEY_READ,&h)==ERROR_SUCCESS) {
  read_registry(h,"WinDir",g.original_windows,sizeof(g.original_windows)); if(!*g.original_windows) read_registry(h,"WinBootDir",g.original_windows,sizeof(g.original_windows)); reg_close(h);
 }
 { U32 n=slen(g.original_windows); while(n>3&&g.original_windows[n-1]=='\\') g.original_windows[--n]=0; }
 notify("Registro CREG aperto in sola lettura. Nessun hive caricato nel registro attivo."); return 1;
 bad: report("CREG_NON_SUPPORTATO_O_DANNEGGIATO",file); offline_close(); return 0;
}
static CregKey *rootkey(void) {
 CregKey *k=cr?cr->root:0,*c; if(!k) return 0;
 if(same(k->name,"HKEY_LOCAL_MACHINE")||same(k->name,"MACHINE")) return k;
 for(c=k->child;c;c=c->next) if(same(c->name,"HKEY_LOCAL_MACHINE")) return c;
 return k;
}
LONG reg_open(HKEY base,const char *path,DWORD options,DWORD access,HKEY *out) {
 CregKey *k; const char *s=path; if(!g.offline) return RegOpenKeyExA(base,path,options,access,out);
 k=base==HKEY_LOCAL_MACHINE?rootkey():(CregKey *)base; if(!k) return ERROR_FILE_NOT_FOUND;
 while(*s) { char part[256]; U32 n=0; CregKey *c; while(*s&&*s!='\\') { if(n+1>=sizeof(part)) return ERROR_MORE_DATA; part[n++]=*s++; } part[n]=0; if(!n) return ERROR_FILE_NOT_FOUND;
  for(c=k->child;c;c=c->next) if(same(c->name,part)) break; if(!c) return ERROR_FILE_NOT_FOUND; k=c; if(*s) ++s;
 }
 *out=(HKEY)k; return ERROR_SUCCESS;
}
LONG reg_close(HKEY h) { return g.offline?ERROR_SUCCESS:RegCloseKey(h); }
LONG reg_enum(HKEY h,DWORD index,char *out,DWORD cap) { CregKey *k; if(!g.offline) return RegEnumKeyA(h,index,out,cap); k=((CregKey *)h)->child; while(k&&index) { --index; k=k->next; } if(!k) return ERROR_NO_MORE_ITEMS; return scopy(out,cap,k->name)?ERROR_SUCCESS:ERROR_MORE_DATA; }
LONG reg_query(HKEY h,const char *name,DWORD *reserved,DWORD *type,BYTE *out,DWORD *size) {
 CregKey *k; U32 pos,i,count; unsigned char *p;
 if(!g.offline) return RegQueryValueExA(h,name,reserved,type,out,size);
 k=h==HKEY_LOCAL_MACHINE?rootkey():(CregKey *)h; if(!k||!k->raw) return ERROR_FILE_NOT_FOUND;
 p=cr->data+k->raw; pos=20+u16(p+12); count=u16(p+14);
 for(i=0;i<count;++i) { U32 ns=u16(p+pos+8),ds=u16(p+pos+10); char key[1024]; if(bytes_name(p+pos+12,ns,key,sizeof(key))&&same(key,name)) { *type=u32(p+pos); if(*size<ds) { *size=ds; return ERROR_MORE_DATA; } memcpy(out,p+pos+12+ns,ds); *size=ds; return ERROR_SUCCESS; } pos+=12+ns+ds; }
 return ERROR_FILE_NOT_FOUND;
}
int remap_offline(const char *input,char out[260]) {
 if(!g.offline) return scopy(out,260,input);
 if(path_inside(input,g.windows)) return scopy(out,260,input);
 if(*g.original_windows&&path_inside(input,g.original_windows)) { const char *rel=input+slen(g.original_windows); if(*rel=='\\') ++rel; if(!*rel) return scopy(out,260,g.windows); if(!safe_relative(rel)) return 0; return path_join(out,g.windows,rel); }
 return 0;
}
