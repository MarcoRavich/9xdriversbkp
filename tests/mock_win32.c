#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
#include "mock_win32.h"
static char rootdir[1024],failwrite[260],failflush[260],mutatedest[260],mutatesource[260],mutatedata[260],canceldest[260],shortalias[260],longalias[260];
static int failmove;
static DWORD last_error;
unsigned mock_done_count;
typedef struct MockHandle { int kind; FILE *file; DIR *dir; char path[2048],winpath[260]; } MockHandle;
typedef struct Value { char name[256],data[2048]; DWORD size,type; } Value;
typedef struct Key { char path[768]; Value values[16]; int count; } Key;
static Key keys[256]; static int key_count;
static DWORD winerror(void) { if(errno==ENOENT) return ERROR_FILE_NOT_FOUND; if(errno==EEXIST) return ERROR_ALREADY_EXISTS; if(errno==EACCES) return 5; if(errno==ENOSPC) return 112; return 31; }
static void hostpath(const char *win,char out[2048]) {
 char part[512],canonical[260]; const char *p=win; size_t n;
 if(*shortalias&&!strncasecmp(win,shortalias,strlen(shortalias))&&(win[strlen(shortalias)]==0||win[strlen(shortalias)]=='\\')) { snprintf(canonical,sizeof(canonical),"%s%s",longalias,win+strlen(shortalias)); p=canonical; }
 snprintf(out,2048,"%s",rootdir);
 if(p[0]&&p[1]==':') { char drive[4]={'/',p[0],0,0}; strcat(out,drive); p+=2; }
 while(*p) {
  DIR *d; struct dirent *e; n=0; while(*p=='\\'||*p=='/') ++p; if(!*p) break;
  while(*p&&*p!='\\'&&*p!='/') { if(n+1>=sizeof(part)) abort(); part[n++]=*p++; } part[n]=0;
  d=opendir(out); if(d) { while((e=readdir(d))) if(!strcasecmp(e->d_name,part)) { snprintf(part,sizeof(part),"%s",e->d_name); break; } closedir(d); }
  if(strlen(out)+strlen(part)+2>=2048) abort(); strcat(out,"/"); strcat(out,part);
 }
}
void mock_init(const char *root) { snprintf(rootdir,sizeof(rootdir),"%s",root); failwrite[0]=failflush[0]=mutatedest[0]=canceldest[0]=shortalias[0]=longalias[0]=0; failmove=0; mock_done_count=0; }
void mock_fail_write_to(const char *name) { snprintf(failwrite,sizeof(failwrite),"%s",name); }
HANDLE WIN GetProcessHeap(void) { return (HANDLE)1; }
void *WIN HeapAlloc(HANDLE h,DWORD flags,DWORD n) { (void)h; (void)flags; return calloc(1,n); }
BOOL WIN HeapFree(HANDLE h,DWORD flags,void *p) { (void)h; (void)flags; free(p); return 1; }
DWORD WIN GetLastError(void) { return last_error; }
DWORD WIN GetFileAttributesA(const char *path) { char p[2048]; struct stat st;
 if(path[0]=='\\' && path[1]=='\\') {
  const char *share=strchr(path+2,'\\');
  if(share && !strchr(share+1,'\\')) { last_error=ERROR_BAD_NETPATH; return INVALID_FILE_ATTRIBUTES; }
 }
 hostpath(path,p); if(lstat(p,&st)) { last_error=winerror(); return INVALID_FILE_ATTRIBUTES; } return S_ISDIR(st.st_mode)?FILE_ATTRIBUTE_DIRECTORY:S_ISLNK(st.st_mode)?FILE_ATTRIBUTE_REPARSE_POINT:FILE_ATTRIBUTE_NORMAL; }
BOOL WIN CreateDirectoryA(const char *path,void *unused) { char p[2048]; (void)unused; hostpath(path,p); if(mkdir(p,0700)) { last_error=winerror(); return 0; } return 1; }
DWORD WIN GetFullPathNameA(const char *in,DWORD cap,char *out,char **part) { size_t n=strlen(in); if(part) *part=0; if(n>=cap) return (DWORD)n+1; memcpy(out,in,n+1); return (DWORD)n; }
DWORD WIN GetShortPathNameA(const char *in,char *out,DWORD cap) { char value[260]; if(GetFileAttributesA(in)==INVALID_FILE_ATTRIBUTES) return 0;
 if(*longalias&&!strncasecmp(in,longalias,strlen(longalias))&&(in[strlen(longalias)]==0||in[strlen(longalias)]=='\\')) snprintf(value,sizeof(value),"%s%s",shortalias,in+strlen(longalias)); else snprintf(value,sizeof(value),"%s",in);
 if(strlen(value)>=cap) return cap+1; strcpy(out,value); return (DWORD)strlen(value); }
HANDLE WIN CreateFileA(const char *name,DWORD access,DWORD share,void *security,DWORD create,DWORD flags,HANDLE template) {
 char p[2048]; MockHandle *h; FILE *f; (void)access;(void)share;(void)security;(void)flags;(void)template;
 hostpath(name,p); f=fopen(p,create==CREATE_NEW?"wbx":"rb"); if(!f) { last_error=winerror(); return INVALID_HANDLE_VALUE; }
 h=calloc(1,sizeof(*h)); if(!h) abort(); h->kind=1; h->file=f; snprintf(h->path,sizeof(h->path),"%s",p); snprintf(h->winpath,sizeof(h->winpath),"%s",name); return h;
}
BOOL WIN ReadFile(HANDLE handle,void *out,DWORD cap,DWORD *n,void *overlapped) { MockHandle *h=handle; (void)overlapped; *n=(DWORD)fread(out,1,cap,h->file); if(ferror(h->file)) { last_error=31; return 0; } return 1; }
BOOL WIN WriteFile(HANDLE handle,const void *data,DWORD size,DWORD *written,void *overlapped) {
 MockHandle *h=handle; (void)overlapped;
 if(*failwrite&&strstr(h->winpath,failwrite)) { *written=0; last_error=112; return 0; }
 *written=(DWORD)fwrite(data,1,size,h->file); if(*written!=size) { last_error=112; return 0; }
 if(*mutatedest&&strstr(h->winpath,mutatedest)) { mutatedest[0]=0; mock_put(mutatesource,mutatedata); }
 if(*canceldest&&strstr(h->winpath,canceldest)) { canceldest[0]=0; g.cancel=1; }
 return 1;
}
DWORD WIN GetFileSize(HANDLE handle,DWORD *high) { MockHandle *h=handle; struct stat st; if(fstat(fileno(h->file),&st)) { last_error=31; return 0xffffffffU; } *high=(DWORD)((unsigned long long)st.st_size>>32); return (DWORD)st.st_size; }
BOOL WIN GetFileTime(HANDLE h,FILETIME *a,FILETIME *b,FILETIME *c) { (void)h; memset(a,0,sizeof(*a)); memset(b,0,sizeof(*b)); memset(c,0,sizeof(*c)); return 1; }
BOOL WIN SetFileTime(HANDLE h,const FILETIME *a,const FILETIME *b,const FILETIME *c) { (void)h;(void)a;(void)b;(void)c;return 1; }
BOOL WIN CloseHandle(HANDLE handle) { MockHandle *h=handle; int r=fclose(h->file); free(h); return r==0; }
BOOL WIN DeleteFileA(const char *path) { char p[2048]; hostpath(path,p); if(unlink(p)) { last_error=winerror(); return 0; } return 1; }
static int next_entry(MockHandle *h,WIN32_FIND_DATAA *fd) {
 struct dirent *e; struct stat st; char p[2048];
 while((e=readdir(h->dir))) {
  if(strlen(h->path)+strlen(e->d_name)+2>=sizeof(p)) abort(); strcpy(p,h->path); strcat(p,"/"); strcat(p,e->d_name);
  if(lstat(p,&st)) continue; memset(fd,0,sizeof(*fd)); snprintf(fd->cFileName,sizeof(fd->cFileName),"%s",e->d_name);
  fd->dwFileAttributes=S_ISDIR(st.st_mode)?FILE_ATTRIBUTE_DIRECTORY:S_ISLNK(st.st_mode)?FILE_ATTRIBUTE_REPARSE_POINT:FILE_ATTRIBUTE_NORMAL;
  fd->nFileSizeLow=(DWORD)st.st_size; return 1;
 }
 last_error=ERROR_NO_MORE_FILES; return 0;
}
HANDLE WIN FindFirstFileA(const char *mask,WIN32_FIND_DATAA *fd) {
 char win[260],*p; MockHandle *h; DIR *dir; char path[2048];
 snprintf(win,sizeof(win),"%s",mask); p=strrchr(win,'\\'); if(!p) { last_error=3; return INVALID_HANDLE_VALUE; } *p=0; hostpath(win,path); dir=opendir(path);
 if(!dir) { last_error=winerror(); return INVALID_HANDLE_VALUE; }
 h=calloc(1,sizeof(*h)); if(!h) abort(); h->kind=2; h->dir=dir; strcpy(h->path,path);
 if(!next_entry(h,fd)) { closedir(dir); free(h); last_error=ERROR_FILE_NOT_FOUND; return INVALID_HANDLE_VALUE; } return h;
}
BOOL WIN FindNextFileA(HANDLE h,WIN32_FIND_DATAA *fd) { return next_entry(h,fd); }
BOOL WIN FindClose(HANDLE handle) { MockHandle *h=handle; closedir(h->dir); free(h); return 1; }
void WIN GetLocalTime(SYSTEMTIME *s) { memset(s,0,sizeof(*s)); s->wYear=2026; s->wMonth=12; s->wDay=3; }
BOOL WIN PostMessageA(HWND w,UINT msg,WPARAM wp,LPARAM lp) { (void)w;(void)wp; if(msg==MSG_LOG) mem_free((void *)lp); if(msg==MSG_DONE) ++mock_done_count; return 1; }
static Key *findkey(const char *path) { int i; for(i=0;i<key_count;++i) if(!strcasecmp(keys[i].path,path)) return &keys[i]; return 0; }
static Key *ensurekey(const char *path) {
 Key *k=findkey(path); char parent[768],*b; if(k) return k;
 if(key_count>=256) abort(); snprintf(parent,sizeof(parent),"%s",path); b=strrchr(parent,'\\'); if(b) { *b=0; ensurekey(parent); }
 k=&keys[key_count++]; memset(k,0,sizeof(*k)); snprintf(k->path,sizeof(k->path),"%s",path); return k;
}
void mock_clear_registry(void) { memset(keys,0,sizeof(keys)); key_count=0; }
void mock_multisz(const char *key,const char *name,const char *value,DWORD size) {
 Key *k=ensurekey(key); Value *v; if(k->count>=16||size>2048) abort(); v=&k->values[k->count++]; snprintf(v->name,sizeof(v->name),"%s",name); memcpy(v->data,value,size); v->size=size; v->type=REG_MULTI_SZ;
}
void mock_value(const char *key,const char *name,const char *value) { Key *k=ensurekey(key); Value *v; if(k->count>=16) abort(); v=&k->values[k->count++]; snprintf(v->name,sizeof(v->name),"%s",name); snprintf(v->data,sizeof(v->data),"%s",value); v->size=(DWORD)strlen(value)+1; v->type=REG_SZ; }
LONG WIN RegOpenKeyExA(HKEY parent,const char *path,DWORD options,DWORD access,HKEY *out) {
 char full[768]; Key *k; (void)options;(void)access;
 if(parent==HKEY_LOCAL_MACHINE) snprintf(full,sizeof(full),"%s",path); else snprintf(full,sizeof(full),"%s\\%s",((Key *)parent)->path,path);
 k=findkey(full); if(!k) return ERROR_FILE_NOT_FOUND; *out=k; return 0;
}
LONG WIN RegCloseKey(HKEY k) { (void)k; return 0; }
LONG WIN RegEnumKeyA(HKEY key,DWORD wanted,char *out,DWORD cap) {
 Key *k=key; int i; unsigned count=0; size_t n=strlen(k->path);
 for(i=0;i<key_count;++i) if(!strncasecmp(keys[i].path,k->path,n)&&keys[i].path[n]=='\\') {
  const char *child=keys[i].path+n+1; if(strchr(child,'\\')) continue;
  if(count++==wanted) { if(strlen(child)>=cap) return ERROR_MORE_DATA; strcpy(out,child); return 0; }
 }
 return ERROR_NO_MORE_ITEMS;
}
LONG WIN RegQueryValueExA(HKEY key,const char *name,DWORD *reserved,DWORD *type,BYTE *data,DWORD *size) {
 Key *k=key; int i; (void)reserved; for(i=0;i<k->count;++i) if(!strcasecmp(k->values[i].name,name)) { Value *v=&k->values[i]; *type=v->type; if(*size<v->size) { *size=v->size; return ERROR_MORE_DATA; } memcpy(data,v->data,v->size); *size=v->size; return 0; } return ERROR_FILE_NOT_FOUND;
}
void mock_put(const char *path,const char *data) {
 char p[2048]; char *s; FILE *f; hostpath(path,p); for(s=p+1;*s;++s) if(*s=='/') { *s=0; if(mkdir(p,0700)&&errno!=EEXIST) abort(); *s='/'; }
 f=fopen(p,"wb"); if(!f) abort(); if(fwrite(data,1,strlen(data),f)!=strlen(data)) abort(); fclose(f);
}
char *mock_read(const char *path) {
 char p[2048]; long n; char *out; FILE *f; hostpath(path,p); f=fopen(p,"rb"); if(!f) return 0; fseek(f,0,SEEK_END); n=ftell(f); rewind(f); out=malloc((size_t)n+1); if(!out) abort(); if(fread(out,1,(size_t)n,f)!=(size_t)n) abort(); out[n]=0; fclose(f); return out;
}

BOOL WIN MoveFileA(const char *source,const char *dest) {
 char a[2048],b[2048]; struct stat st; if(failmove) { last_error=5; return 0; } hostpath(source,a); hostpath(dest,b);
 if(!lstat(b,&st)) { last_error=ERROR_ALREADY_EXISTS; return 0; }
 if(rename(a,b)) { last_error=winerror(); return 0; } return 1;
}
BOOL WIN FlushFileBuffers(HANDLE handle) { MockHandle *h=handle; if(*failflush&&strstr(h->winpath,failflush)) { last_error=112; return 0; } return fflush(h->file)==0; }
DWORD WIN SetFilePointer(HANDLE handle,LONG distance,LONG *high,DWORD method) {
 MockHandle *h=handle; long p; if(high&&*high) { last_error=87; return 0xffffffffU; }
 if(fseek(h->file,distance,method==FILE_BEGIN?SEEK_SET:method==FILE_CURRENT?SEEK_CUR:SEEK_END)) { last_error=31; return 0xffffffffU; }
 p=ftell(h->file); if(p<0) { last_error=31; return 0xffffffffU; } if(high) *high=0; return (DWORD)p;
}
int WIN MessageBoxA(HWND w,const char *text,const char *caption,UINT flags) { (void)w;(void)text;(void)caption;(void)flags; return 1; }
void mock_putn(const char *path,const void *data,DWORD size) {
 char p[2048],*s; FILE *f; hostpath(path,p);
 for(s=p+1;*s;++s) if(*s=='/') { *s=0; if(mkdir(p,0700)&&errno!=EEXIST) abort(); *s='/'; }
 f=fopen(p,"wb"); if(!f) abort(); if(fwrite(data,1,size,f)!=size) abort(); fclose(f);
}

void mock_fail_flush_to(const char *name) { snprintf(failflush,sizeof(failflush),"%s",name); }
void mock_fail_move(int enabled) { failmove=enabled; }
void mock_mutate_on_write(const char *destination,const char *source,const char *replacement) { snprintf(mutatedest,sizeof(mutatedest),"%s",destination); snprintf(mutatesource,sizeof(mutatesource),"%s",source); snprintf(mutatedata,sizeof(mutatedata),"%s",replacement); }
void mock_cancel_on_write(const char *destination) { snprintf(canceldest,sizeof(canceldest),"%s",destination); }
void mock_alias(const char *short_name,const char *long_name) { snprintf(shortalias,sizeof(shortalias),"%s",short_name); snprintf(longalias,sizeof(longalias),"%s",long_name); }
