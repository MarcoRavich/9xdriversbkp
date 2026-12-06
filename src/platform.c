#include "advanced.h"
Context g;
HANDLE g_heap;
void *mem_alloc(U32 n) { void *p=HeapAlloc(g_heap,HEAP_ZERO_MEMORY,n?n:1); if(!p) { g.oom=1; g.fatal=1; } return p; }
void mem_free(void *p) { if(p) HeapFree(g_heap,0,p); }
void notify(const char *s) { char *p; if(g.external_log) { write_text(g.external_log,s); write_text(g.external_log,"\r\n"); } if(!g.window) return; p=dupstr(s); if(p&&!PostMessageA(g.window,MSG_LOG,0,(LPARAM)p)) mem_free(p); }
int write_text(HANDLE h,const char *s) { DWORD n=slen(s),done=0; if(!h||h==INVALID_HANDLE_VALUE) return 0; if(!WriteFile(h,s,n,&done,0)||done!=n) { g.fatal=1; return 0; } return 1; }
void report(const char *code,const char *detail) {
 char line[1200],num[16];
 scopy(line,sizeof(line),code); scat(line,sizeof(line)," | D"); number((U32)g.current_device,num); scat(line,sizeof(line),num); scat(line,sizeof(line)," | ");
 if(!scat(line,sizeof(line),detail)) scopy(line,sizeof(line),"ERROR - message too long");
 scat(line,sizeof(line),"\r\n");
 if(g.log) write_text(g.log,line);
 if(g.external_log) write_text(g.external_log,line);
 if(!same(code,"INFO")) { ++g.warnings; if(g.warnings<=100&&g.window) notify(line); }
}
void report_error(const char *code,const char *detail,DWORD error) { char text[1000],n[16]; scopy(text,sizeof(text),detail); scat(text,sizeof(text)," [Win32 error "); number(error,n); scat(text,sizeof(text),n); scat(text,sizeof(text),"]"); report(code,text); }
void csv_row(HANDLE h,const char **fields,int n) {
 int i; for(i=0;i<n;++i) {
  const unsigned char *p=(const unsigned char *)(fields[i]?fields[i]:""); char b[512]; U32 k=0;
  if(i) write_text(h,";"); write_text(h,"\"");
  /* Prevent spreadsheet formulas when opening an inventory in Excel. */
  if(*p=='='||*p=='+'||*p=='-'||*p=='@'||*p=='\t'||*p=='\r') write_text(h,"'");
  while(*p) { char c=(char)*p++; if(c=='\r'||c=='\n') c=' '; if(k>=sizeof(b)-3) { b[k]=0; write_text(h,b); k=0; } b[k++]=c; if(c=='"') b[k++]='"'; }
  b[k]=0; if(k) write_text(h,b); write_text(h,"\"");
 }
 write_text(h,"\r\n");
}
int is_file(const char *p) { DWORD a=GetFileAttributesA(p); return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY); }
int is_dir(const char *p) { DWORD a=GetFileAttributesA(p); return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY); }
static int absolute_local(const char *p) { return ((p[0]>='A'&&p[0]<='Z')||(p[0]>='a'&&p[0]<='z'))&&p[1]==':'&&p[2]=='\\'; }
static int within(const char *path,const char *root) { U32 n=slen(root); return starts(path,root)&&(!path[n]||path[n]=='\\'||(n&&root[n-1]=='\\')); }
int normalize_destination(const char *input,char out[260]) {
 char temp[260],ancestor[260],winshort[260],shortp[260]; DWORD n; U32 k;
 if(!scopy(temp,sizeof(temp),input)) return 0;
 for(k=0;temp[k];++k) if(temp[k]=='/') temp[k]='\\';
 /* Require an absolute local path or UNC; do not silently use the working directory. */
 if(!absolute_local(temp)&&!(temp[0]=='\\'&&temp[1]=='\\'&&temp[2])) return 0;
 n=GetFullPathNameA(temp,sizeof(temp),out,0); if(!n||n>=sizeof(temp)||n>140) return 0;
 while(n>3&&out[n-1]=='\\') out[--n]=0;
 if(!safe_relative(out+(absolute_local(out)?3:2))&&n!=3) return 0;
 if(within(out,g.windows)) return 0;
 if(!GetShortPathNameA(g.windows,winshort,sizeof(winshort))) return 0;
 scopy(ancestor,sizeof(ancestor),out);
 while(!is_dir(ancestor)) { char *p=(char *)base_name(ancestor); if(p==ancestor||p<=ancestor+3) { ancestor[3]=0; break; } p[-1]=0; }
 if(GetShortPathNameA(ancestor,shortp,sizeof(shortp))&&within(shortp,winshort)) return 0;
 return 1;
}
int make_dirs(const char *path) {
 char p[260]; U32 i,start=3;
 if(!scopy(p,sizeof(p),path)) return 0;
 if(!path_without_reparse(path,1)) return 0;
 if(is_dir(p)) return 1;
 if(p[0]=='\\'&&p[1]=='\\') { start=2; while(p[start]&&p[start]!='\\') ++start; if(!p[start]) return 0; ++start; while(p[start]&&p[start]!='\\') ++start; if(!p[start]) return is_dir(p); ++start; }
 else if(!absolute_local(p)) return 0;
 for(i=start;;++i) if(p[i]=='\\'||!p[i]) { char c=p[i]; p[i]=0; if(!is_dir(p)&&!CreateDirectoryA(p,0)) { DWORD e=GetLastError(); if(!is_dir(p)) { report_error("DIRECTORY",p,e); return 0; } } p[i]=c; if(!c) break; }
 return 1;
}
int make_parent(const char *path) { char p[260]; char *b; if(!scopy(p,sizeof(p),path)) return 0; b=(char *)base_name(p); if(b==p) return 0; if(b==p+3) p[3]=0; else b[-1]=0; return make_dirs(p); }
int read_registry(HKEY key,const char *name,char *out,DWORD cap) {
 DWORD type=0,n=cap; LONG r; U32 i;
 out[0]=0; r=reg_query(key,name,0,&type,(BYTE *)out,&n);
 if(r!=ERROR_SUCCESS) { out[0]=0; if(r!=ERROR_FILE_NOT_FOUND) report_error("REG_VALUE",name,(DWORD)r); return 0; }
 if(type!=REG_SZ&&type!=REG_EXPAND_SZ&&type!=REG_MULTI_SZ) { out[0]=0; return 0; }
 if(n>=cap) { if(n>cap||out[cap-1]) { out[0]=0; report("REG_VALUE_TOO_LONG",name); return 0; } }
 else out[n]=0;
 if(type==REG_MULTI_SZ) for(i=0;i+1<n;++i) if(!out[i]&&out[i+1]) out[i]='|';
 return 1;
}
U32 name_hash(const char *s) { U32 h=2166136261U; while(*s) { unsigned char c=(unsigned char)*s++; if(c>='A'&&c<='Z') c+=32; h=(h^c)*16777619U; } return h&2047U; }
FileNode *find_files(const char *s) { return g.hash[name_hash(base_name(s))]; }
void scan_directory(const char *path,int depth) {
 WIN32_FIND_DATAA fd; HANDLE h; char mask[260],full[260]; DWORD err;
 if(g.cancel||g.fatal) return;
 if(depth>32) { report("DIRECTORY_DEPTH_LIMIT",path); return; }
 if(!path_join(mask,path,"*")) { report("PATH_TOO_LONG",path); return; }
 h=FindFirstFileA(mask,&fd); if(h==INVALID_HANDLE_VALUE) { err=GetLastError(); if(err!=ERROR_FILE_NOT_FOUND) report_error("DIRECTORY_READ",path,err); return; }
 do {
  if(g.cancel||g.fatal) break;
  if(same(fd.cFileName,".")||same(fd.cFileName,"..")) continue;
  if(!path_join(full,path,fd.cFileName)) { report("PATH_TOO_LONG",fd.cFileName); continue; }
  if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) { report("REPARSE_POINT",full); continue; }
  if(*g.run&&path_inside(full,g.run)) continue;
  if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) { scan_directory(full,depth+1); continue; }
  if(g.filecount>=FILE_LIMIT) { report("INDEX_LIMIT","The index reached 60000 files. Name lookup is incomplete."); g.fatal=1; break; }
  { U32 len=slen(full),hash; FileNode *f=mem_alloc(sizeof(*f)+len); if(!f) break; memcpy(f->path,full,len+1); f->base=(char *)base_name(f->path); hash=name_hash(f->base); f->hashnext=g.hash[hash]; g.hash[hash]=f; f->next=g.files; g.files=f; ++g.filecount; }
 } while(FindNextFileA(h,&fd));
 err=GetLastError(); FindClose(h);
 if(!g.cancel&&!g.fatal&&err!=ERROR_NO_MORE_FILES) report_error("ENUM_DIRECTORY",path,err);
}
/* A single worker owns both sequential transfer and verification. */
static unsigned char transfer_buffer[16384];
/* Compute both digests in a single sequential pass when CRC is requested. */
static int file_digest(const char *path,U32 *size,U32 *crc,char hex[65]) {
 HANDLE h;
 SHA256 digest;
 DWORD n,high=0,expected;
 U32 total=0,c=0xffffffffU;
 int ok=1;
 h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
 if(h==INVALID_HANDLE_VALUE) return 0;
 expected=GetFileSize(h,&high);
 if(high || expected==0xffffffffU) ok=0;
 sha_init(&digest);
 while(ok) {
  if((g.cancel && !g.finalizing) || !ReadFile(h,transfer_buffer,sizeof(transfer_buffer),&n,0)) { ok=0; break; }
  if(!n) break;
  if(n>expected-total) { ok=0; break; }
  total+=n;
  sha_update(&digest,transfer_buffer,n);
  if(crc) c=crc_update(c,transfer_buffer,n);
 }
 if(!CloseHandle(h) || total!=expected) ok=0;
 if(!ok) return 0;
 *size=total;
 if(crc) *crc=c^0xffffffffU;
 sha_finish(&digest,hex);
 return 1;
}
int sha_file(const char *path,U32 *size,char hex[65]) { return file_digest(path,size,0,hex); }
int copy_verified(const char *source,const char *dest,U32 *size,U32 *crc) {
 HANDLE in,out; DWORD n,w,high=0,expected,error=0; U32 bytes=0,c=0xffffffffU,checkn=0,checkc=0; FILETIME a,b,d; int hastime,ok=1; SHA256 digest; char copiedsha[65],checksha[65]; U32 checksize;
 *size=0; *crc=0; if(g.cancel||g.fatal) return 0;
 if(same(source,dest)) { report("SOURCE_COLLISION",source); return 0; }
 if(!path_without_reparse(source,0) || !path_without_reparse(dest,1)) { report("UNSAFE_OR_UNAVAILABLE_COPY_PATH",source); return 0; }
 if(!make_parent(dest)) return 0;
 if(is_file(dest)) {
  U32 sn,sc; if(file_digest(source,&sn,&sc,copiedsha)&&file_digest(dest,&checkn,&checkc,checksha)&&sn==checkn&&sc==checkc&&same(copiedsha,checksha)) { *size=sn; *crc=sc; return 2; }
  report("BACKUP_COLLISION",dest); return 0;
 }
 in=CreateFileA(source,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
 if(in==INVALID_HANDLE_VALUE) { report_error("FILE_READ",source,GetLastError()); return 0; }
 expected=GetFileSize(in,&high); if(high||expected==0xffffffffUL) { CloseHandle(in); report("FILE_SIZE",source); return 0; }
 hastime=GetFileTime(in,&a,&b,&d); sha_init(&digest);
 out=CreateFileA(dest,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
 if(out==INVALID_HANDLE_VALUE) { error=GetLastError(); CloseHandle(in); report_error("FILE_CREATE",dest,error); return 0; }
 for(;;) {
  if(g.cancel) { ok=0; break; }
  if(!ReadFile(in,transfer_buffer,sizeof(transfer_buffer),&n,0)) { error=GetLastError(); ok=0; break; }
  if(!n) break;
  if(bytes>0xffffffffU-n) { ok=0; break; }
  if(!WriteFile(out,transfer_buffer,n,&w,0)||w!=n) { error=GetLastError(); ok=0; break; }
  bytes+=n; c=crc_update(c,transfer_buffer,n); sha_update(&digest,transfer_buffer,n);
 }
 if(hastime&&!SetFileTime(out,&a,&b,&d)) report_error("FILE_TIME",dest,GetLastError());
 if(ok&&!FlushFileBuffers(out)) { ok=0; error=GetLastError(); }
 if(!CloseHandle(out)) { ok=0; error=GetLastError(); }
 CloseHandle(in);
 c^=0xffffffffU; sha_finish(&digest,copiedsha);
 if(ok&&(bytes!=expected||!file_digest(dest,&checkn,&checkc,checksha)||checkn!=bytes||checkc!=c||!same(checksha,copiedsha))) { ok=0; report("DESTINATION_DIGEST_MISMATCH",dest); }
 if(ok&&(!sha_file(source,&checksize,checksha)||checksize!=bytes||!same(checksha,copiedsha))) { ok=0; report("SOURCE_CHANGED_OR_SHA256_MISMATCH",source); }
 if(!ok) { if(!DeleteFileA(dest)) { g.fatal=1; report_error("INCOMPLETE_FILE_DELETE_FAILED",dest,GetLastError()); } if(!g.cancel) report_error("COPY_FAILED",source,error); return 0; }
 *size=bytes; *crc=c; ++g.copied; return 1;
}
void manifest(const char *inf,const char *section,const char *wanted,const char *source,const char *dest,const char *status,U32 size,U32 crc) {
 char id[16],sz[16],cr[9]; const char *row[9]; number(g.current_device,id); number(size,sz); hex32(crc,cr);
 row[0]=id; row[1]=path_inside(inf,g.run)?inf+slen(g.run)+1:inf; row[2]=section; row[3]=wanted; row[4]=path_inside(source,g.run)?source+slen(g.run)+1:source; row[5]=path_inside(dest,g.run)?dest+slen(g.run)+1:dest; row[6]=status; row[7]=sz; row[8]=cr; csv_row(g.manifest,row,9);
}
Inf *load_inf(const char *path) {
 HANDLE h; DWORD n,high=0,size; char *data; Inf *inf;
 h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
 if(h==INVALID_HANDLE_VALUE) { report_error("INF_READ",path,GetLastError()); return 0; }
 size=GetFileSize(h,&high); if(high||size>4*1024*1024U) { CloseHandle(h); report("INF_SIZE",path); return 0; }
 data=mem_alloc(size+1); if(!data) { CloseHandle(h); return 0; }
 if(!ReadFile(h,data,size,&n,0)||n!=size) { DWORD e=GetLastError(); CloseHandle(h); mem_free(data); report_error("INF_READ",path,e); return 0; }
 CloseHandle(h); data[size]=0; inf=inf_parse(data,size); mem_free(data);
 if(!inf||inf->error) { char e[16],msg[500]; number(inf?(U32)inf->error:1,e); scopy(msg,sizeof(msg),path); scat(msg,sizeof(msg)," [parser error "); scat(msg,sizeof(msg),e); scat(msg,sizeof(msg),"]"); report("INF_PARSE_FAILED",msg); inf_free(inf); return 0; }
 return inf;
}
