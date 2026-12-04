#include "advanced.h"
Options opt;
int path_inside(const char *p,const char *r) { U32 n=slen(r); return n&&starts(p,r)&&(!p[n]||p[n]=='\\'||r[n-1]=='\\'); }
/* Check both long names and existing 8.3 aliases before creating output.
   Failure to resolve an existing protected root is treated conservatively. */
int protected_path(const char *path,const char *root) {
 char shortroot[260],shortparent[260],parent[260]; DWORD n;
 if(!*root) return 0; if(path_inside(path,root)) return 1;
 n=GetShortPathNameA(root,shortroot,sizeof(shortroot)); if(!n||n>=sizeof(shortroot)) return 1;
 if(!scopy(parent,sizeof(parent),path)) return 1;
 while(!is_dir(parent)) { char *last=(char *)base_name(parent); if(last==parent||last<=parent+3) { parent[3]=0; break; } last[-1]=0; }
 n=GetShortPathNameA(parent,shortparent,sizeof(shortparent)); if(!n||n>=sizeof(shortparent)) return 1;
 return path_inside(shortparent,shortroot);
}
/* Inspect each existing component, including the drive root or UNC share.
   Only a genuine "not found" may end an output path check early. */
int path_without_reparse(const char *path,int allow_missing) {
 char prefix[260];
 U32 i,share_end=0;
 if(!scopy(prefix,sizeof(prefix),path)) return 0;
 if(prefix[0]=='\\' && prefix[1]=='\\') {
  i=2;
  while(prefix[i] && prefix[i]!='\\') ++i;
  if(i==2 || !prefix[i] || !prefix[i+1]) return 0;
  for(++i;prefix[i] && prefix[i]!='\\';++i) {}
  share_end=i;
 } else {
  if(slen(prefix)<3 || prefix[1]!=':' || prefix[2]!='\\') return 0;
  i=3;
 }
 for(;;) {
  char saved=prefix[i];
  DWORD attrs,error;
  prefix[i]=0;
  attrs=GetFileAttributesA(prefix);
  if(attrs==INVALID_FILE_ATTRIBUTES) {
   error=GetLastError();
   /* GetFileAttributesA may reject a bare UNC share. Its children can
      still be checked normally, starting with the first real component. */
   if(i==share_end && saved && error==ERROR_BAD_NETPATH)
    attrs=FILE_ATTRIBUTE_DIRECTORY;
   else return allow_missing && (error==ERROR_PATH_NOT_FOUND || error==ERROR_FILE_NOT_FOUND);
  }
  if(attrs&FILE_ATTRIBUTE_REPARSE_POINT) return 0;
  if(!saved) return 1;
  if(!(attrs&FILE_ATTRIBUTE_DIRECTORY)) return 0;
  prefix[i]=saved;
  if(saved=='\\') ++i;
  while(prefix[i] && prefix[i]!='\\') ++i;
 }
}
int validate_input_dir(const char *input,char out[260]) {
 DWORD n; U32 i; char t[260]; if(!scopy(t,sizeof(t),input)) return 0;
 for(i=0;t[i];++i) if(t[i]=='/') t[i]='\\';
 if(!((slen(t)>=3&&t[1]==':'&&t[2]=='\\')||(t[0]=='\\'&&t[1]=='\\'))) return 0;
 n=GetFullPathNameA(t,260,out,0); if(!n||n>=260) return 0;
 while(n>3&&out[n-1]=='\\') out[--n]=0;
 if(n>3&&!safe_relative(out+(out[1]==':'?3:2))) return 0;
 return path_without_reparse(out,0)&&is_dir(out);
}
int read_bytes(const char *path,unsigned char **bytes,U32 *size,U32 limit) {
 HANDLE h; DWORD high=0,n,got; unsigned char *p; *bytes=0; *size=0;
 h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0); if(h==INVALID_HANDLE_VALUE) return 0;
 n=GetFileSize(h,&high); if(high||n>limit) { CloseHandle(h); return 0; }
 p=mem_alloc(n+1); if(!p) { CloseHandle(h); return 0; }
 if(!ReadFile(h,p,n,&got,0)||got!=n) { CloseHandle(h); mem_free(p); return 0; }
 CloseHandle(h); p[n]=0; *bytes=p; *size=n; return 1;
}
int write_bytes_new(const char *path,const void *data,U32 size) {
 HANDLE h; DWORD n; int ok;
 if(!make_parent(path)) return 0;
 h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(h==INVALID_HANDLE_VALUE) return 0;
 ok=WriteFile(h,data,size,&n,0)&&n==size; if(ok&&!FlushFileBuffers(h)) ok=0; if(!CloseHandle(h)) ok=0;
 if(!ok) DeleteFileA(path); return ok;
}
/* Compute both digests in a single sequential pass when CRC is requested. */
int file_digest(const char *path,U32 *size,U32 *crc,char hex[65]) {
 HANDLE h;
 SHA256 digest;
 DWORD n,high=0,expected;
 U32 total=0,c=0xffffffffU;
 unsigned char *buf=g.buffer;
 int ok=1;
 h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
 if(h==INVALID_HANDLE_VALUE) return 0;
 expected=GetFileSize(h,&high);
 if(high || expected==0xffffffffU) ok=0;
 if(ok && !buf) buf=mem_alloc(16384);
 sha_init(&digest);
 while(ok && buf) {
  if((g.cancel && !g.finalizing) || !ReadFile(h,buf,16384,&n,0)) { ok=0; break; }
  if(!n) break;
  if(n>expected-total) { ok=0; break; }
  total+=n;
  sha_update(&digest,buf,n);
  if(crc) c=crc_update(c,buf,n);
 }
 if(!CloseHandle(h) || !buf || total!=expected) ok=0;
 if(buf!=g.buffer) mem_free(buf);
 if(!ok) return 0;
 *size=total;
 if(crc) *crc=c^0xffffffffU;
 sha_finish(&digest,hex);
 return 1;
}
int sha_file(const char *path,U32 *size,char hex[65]) { return file_digest(path,size,0,hex); }
void release_devices(void) { Device *d=g.devices; while(d) { Device *next=d->next; Association *a=d->associations; while(a) { Association *b=a->next; mem_free(a); a=b; } mem_free(d); d=next; } g.devices=g.last=0; }
void release_files(void) { FileNode *f=g.files; while(f) { FileNode *n=f->next; mem_free(f); f=n; } g.files=0; memset(g.hash,0,sizeof(g.hash)); }
void finish_resources(void) { release_devices(); release_files(); media_close(); offline_close(); mem_free(g.buffer); g.buffer=0; }
static int id_selected(U32 id) { char token[16]; const char *p=opt.ids; if(!*p) return 1; number(id,token); while(*p) { U32 n=0; const char *b=p; while(*p&&*p!=',') { ++p; ++n; } if(slen(token)==n) { U32 i; for(i=0;i<n&&token[i]==b[i];++i) {} if(i==n) return 1; } if(*p) ++p; } return 0; }
void apply_filters(void) { Device *d; g.selected_count=0; for(d=g.devices;d;d=d->next) { d->selected=(!*opt.class_filter||contains(d->class_name,opt.class_filter))&&(!*opt.provider_filter||contains(d->provider,opt.provider_filter))&&(!opt.exclude_microsoft||!contains(d->provider,"Microsoft"))&&id_selected(d->id); if(d->selected) ++g.selected_count; } }
void attach_hardware(Device *d,const char *path,const char *description,const char *hardware) {
 Association *a; if(!d) return; a=mem_alloc(sizeof(*a)); if(!a) return;
 scopy(a->path,sizeof(a->path),path); scopy(a->description,sizeof(a->description),description); scopy(a->hardware,sizeof(a->hardware),hardware); a->next=d->associations; d->associations=a;
 if(*hardware&&!contains(d->hardware,hardware)) { if(slen(d->hardware)+slen(hardware)+2>=sizeof(d->hardware)) report("HARDWARE_ID_LIMIT",d->key); else { if(*d->hardware) scat(d->hardware,sizeof(d->hardware),"|"); scat(d->hardware,sizeof(d->hardware),hardware); } }
}
void enrich_devices(void) {
 Device *d; for(d=g.devices;d&&!g.cancel&&!g.fatal;d=d->next) {
  char p[260],folder[260],expanded[512],v[512]; Inf *inf; const char *x; U32 n=0;
  while(d->key[n]&&d->key[n]!='\\'&&n+1<sizeof(d->class_name)) { d->class_name[n]=d->key[n]; ++n; } d->class_name[n]=0;
  if(!*d->infname) continue;
  if(slen(d->infname)>2&&d->infname[1]==':') { if(!remap_offline(d->infname,p)) continue; }
  else { if(!safe_relative(d->infname)||!path_join(folder,g.windows,"INF")||!path_join(p,folder,d->infname)) continue; if(!is_file(p)&&path_join(folder,g.windows,"INF\\OTHER")) path_join(p,folder,d->infname); }
  if(!is_file(p)) continue; inf=load_inf(p); if(!inf) continue;
  x=inf_value(inf,"Version","Provider"); if(!*d->provider&&x&&inf_expand(inf,x,expanded,sizeof(expanded))&&csv_field(expanded,0,v,sizeof(v))==1) scopy(d->provider,sizeof(d->provider),v);
  x=inf_value(inf,"Version","DriverVer"); if(x) { if(!*d->date&&csv_field(x,0,v,sizeof(v))==1) scopy(d->date,sizeof(d->date),v); if(!*d->version&&csv_field(x,1,v,sizeof(v))==1) scopy(d->version,sizeof(d->version),v); }
  inf_free(inf);
 }
}
void write_inventory(void) { Device *d; const char *head[]={"Driver_ID","Enum_key","Class_key","Device_description","Hardware_ID"}; csv_row(g.inventory,head,5); for(d=g.devices;d;d=d->next) if(d->selected) { Association *a; char id[16]; number(d->id,id); for(a=d->associations;a;a=a->next) { const char *r[]={id,a->path,d->key,a->description,a->hardware}; csv_row(g.inventory,r,5); } } }
static void runname(char out[16],const char *prefix,U32 i) { scopy(out,16,prefix); out[3]=(char)('0'+i/1000); out[4]=(char)('0'+(i/100)%10); out[5]=(char)('0'+(i/10)%10); out[6]=(char)('0'+i%10); out[7]=0; }
int allocate_run(const char *base,const char *prefix) {
 U32 i; char name[16],p[260]; const char *names[]={"WRK","BAK","PAR","INT","ERR","PRE","CMP","LST"}; unsigned j; (void)prefix;
 if(!make_dirs(base)) return 0;
 for(i=1;i<=9999;++i) {
  for(j=0;j<sizeof(names)/sizeof(names[0]);++j) { runname(name,names[j],i); if(!path_join(p,base,name)) return 0; if(GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES) break; }
  if(j<sizeof(names)/sizeof(names[0])) continue;
  runname(name,"WRK",i); if(!path_join(p,base,name)) return 0;
  if(!CreateDirectoryA(p,0)) { if(GetLastError()==ERROR_ALREADY_EXISTS) continue; return 0; }
  scopy(g.run,sizeof(g.run),p); g.run_id=i; if(!path_join(p,g.run,"WORKING.TXT")||!write_bytes_new(p,"IN_PROGRESS\r\nThis backup is unfinished.\r\n",slen("IN_PROGRESS\r\nThis backup is unfinished.\r\n"))) return 0;
  return 1;
 }
 return 0;
}
int finalize_run(const char *state,const char *prefix) {
 char path[260],name[16],final[260]; int ok;
 if(!path_join(path,g.run,"STATUS.TXT")||!write_bytes_new(path,state,slen(state))) return 0;
 g.finalizing=1; ok=write_portable_manifest(state); g.finalizing=0; if(!ok) return 0;
 runname(name,prefix,g.run_id); if(!path_join(final,g.outbase,name)) return 0;
 if(!path_join(path,g.run,"WORKING.TXT")||!DeleteFileA(path)) return 0;
 if(!MoveFileA(g.run,final)) { write_bytes_new(path,"FINALIZATION FAILED\r\n",slen("FINALIZATION FAILED\r\n")); return 0; }
 scopy(g.run,sizeof(g.run),final); scopy(g.result,sizeof(g.result),final); return 1;
}
