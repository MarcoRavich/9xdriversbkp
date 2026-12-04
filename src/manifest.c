/* Portable, bounded, non-executable manifest. ANSI strings are escaped, never evaluated. */
#include "advanced.h"
#define MAN_LIMIT (32U*1024U*1024U)
static int uint_value(const char *s,U32 *out) { U32 n=0; if(!*s) return 0; while(*s) { unsigned c=(unsigned)(*s++-'0'); if(c>9||n>(0xffffffffU-c)/10) return 0; n=n*10+c; } *out=n; return 1; }
static int good_id(const char *s) { U32 n; return s[0]=='D'&&s[1]!='0'&&uint_value(s+1,&n)&&n>0&&n<=DEVICE_LIMIT; }
static int good_sha(const char *s) { int i; if(slen(s)!=64) return 0; for(i=0;i<64;++i) if(!((s[i]>='0'&&s[i]<='9')||(s[i]>='A'&&s[i]<='F')||(s[i]>='a'&&s[i]<='f'))) return 0; return 1; }
/* Normalize on input so comparison and preparation can consume v1 archives. */
static const char *english_state(const char *s) {
 static const char *const states[][2]={
  {"COMPLETO","COMPLETE"},{"PARZIALE","PARTIAL"},{"INTERROTTO","CANCELLED"},
  {"ERRORE","ERROR"},{"COPIATO_NON_COLLAUDATO","COPIED_UNTESTED"},
  {"SOLO_INF","INF_ONLY"},{"DA_VERIFICARE","REVIEW_REQUIRED"},{"NON_ELABORATO","UNPROCESSED"}
 };
 unsigned i;
 for(i=0;i<sizeof(states)/sizeof(states[0]);++i) if(same(s,states[i][0])) return states[i][1];
 return s;
}
static int work_marker(const char *name) { return same(name,"WORKING.TXT") || same(name,"IN_CORSO.TXT"); }
static int good_state(const char *s) { return same(s,"COMPLETE")||same(s,"PARTIAL")||same(s,"CANCELLED")||same(s,"ERROR"); }
static int escaped(HANDLE h,const char *s) {
 char b[512]; U32 n=0; for(;*s;++s) { char c=*s; if(n>sizeof(b)-4) { b[n]=0; if(!write_text(h,b)) return 0; n=0; }
  if(c=='\\'||c=='\t'||c=='\n'||c=='\r') { b[n++]='\\'; b[n++]=c=='\t'?'t':c=='\n'?'n':c=='\r'?'r':'\\'; }
  else { if((unsigned char)c<32) return 0; b[n++]=c; }
 } b[n]=0; return write_text(h,b);
}
static int record(HANDLE h,const char **f,int n) { int i; for(i=0;i<n;++i) { if(i&&!write_text(h,"\t")) return 0; if(!escaped(h,f[i])) return 0; } return write_text(h,"\r\n"); }
void portable_package(Device *d,const char *state) { scopy(d->state,sizeof(d->state),state); }
static ManifestPackage *package_id(BackupManifest *m,const char *id) { ManifestPackage *p; for(p=m->pkgs;p;p=p->next) if(same(p->id,id)) return p; return 0; }
static ManifestFile *file_path(BackupManifest *m,const char *path) { ManifestFile *f; for(f=m->hash[name_hash(path)];f;f=f->hashnext) if(same(f->path,path)) return f; return 0; }
static int manifest_walk(const char *root,const char *rel,int depth,HANDLE h,U32 *count,BackupManifest *verify) {
 char dir[260],mask[260],child[260],full[260]; HANDLE search; WIN32_FIND_DATAA fd; DWORD error; int ok=1;
 if(depth>32||(!g.finalizing&&g.cancel)) return 0;
 if(*rel) { if(!path_join(dir,root,rel)) return 0; } else scopy(dir,sizeof(dir),root);
 if(!path_join(mask,dir,"*")) return 0;
 search=FindFirstFileA(mask,&fd); if(search==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND;
 do {
  if(same(fd.cFileName,".")||same(fd.cFileName,"..")) continue;
  if(!*rel&&(same(fd.cFileName,"MANIFEST.DSV")||work_marker(fd.cFileName))) continue;
  if(!path_join(child,rel,fd.cFileName)||!safe_relative(child)||!path_join(full,root,child)||(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) { report("MANIFEST_INVALID_PATH",fd.cFileName); ok=0; break; }
  if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) { if(!manifest_walk(root,child,depth+1,h,count,verify)) { ok=0; break; } continue; }
  if(++*count>FILE_LIMIT) { ok=0; break; }
  if(verify) { if(!file_path(verify,child)) { report("UNEXPECTED_FILE",child); ok=0; } }
  else {
   U32 size; char sz[16],sha[65],owner[16]; const char *row[5]; const char *slash=child; U32 n=0;
   if(!sha_file(full,&size,sha)) { report("MANIFEST_HASH_FAILED",child); ok=0; break; }
   while(*slash&&*slash!='\\'&&n+1<sizeof(owner)) owner[n++]=*slash++; owner[n]=0;
   if(*slash!='\\'||!good_id(owner)) scopy(owner,sizeof(owner),"-");
   number(size,sz); row[0]="F"; row[1]=owner; row[2]=child; row[3]=sz; row[4]=sha; if(!record(h,row,5)) { ok=0; break; }
  }
  if(g.cancel&&!g.finalizing) { ok=0; break; }
 } while(FindNextFileA(search,&fd));
 error=GetLastError(); FindClose(search); if(ok&&error!=ERROR_NO_MORE_FILES) ok=0; return ok;
}
int write_portable_manifest(const char *state) {
 char path[260],n[16],os[32]; HANDLE h; Device *d; U32 count=0,packages=0; int ok=1;
 if(!good_state(state)||!path_join(path,g.run,"MANIFEST.DSV")) return 0;
 h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(h==INVALID_HANDLE_VALUE) return 0;
 number(g.os_minor,n); scopy(os,sizeof(os),"9x-4."); scat(os,sizeof(os),n);
 { const char *s[]={"S",state}; const char *o[]={"O",os}; ok=write_text(h,"DS9X\t2\r\n")&&record(h,s,2)&&record(h,o,2); }
 for(d=g.devices;d&&ok;d=d->next) if(d->selected) {
  char id[16]; const char *p[13]; number(d->id,n); scopy(id,sizeof(id),"D"); scat(id,sizeof(id),n);
  p[0]="P"; p[1]=id; p[2]=d->key; p[3]=d->class_name; p[4]=d->description; p[5]=d->provider; p[6]=d->date; p[7]=d->version; p[8]=d->infname; p[9]=d->section; p[10]=d->hardware; p[11]=*d->state?d->state:"UNPROCESSED"; p[12]=d->linked?"ENUM":"CLASS";
  ok=record(h,p,13); ++packages;
 }
 if(ok) ok=manifest_walk(g.run,"",0,h,&count,0);
 if(ok) { char nf[16],np[16]; const char *z[]={"Z",nf,np}; number(count,nf); number(packages,np); ok=record(h,z,3); }
 if(ok&&!FlushFileBuffers(h)) ok=0; if(!CloseHandle(h)) ok=0; if(!ok) DeleteFileA(path); return ok;
}
/* Decode one record in place. Unknown escapes, control characters, empty record and
   oversized inputs fail closed. No registry imports, object deserialization or shell. */
static int split(char *line,char **field,int cap) {
 char *r=line,*w=line; int n=1; field[0]=w;
 while(*r) {
  unsigned char c=(unsigned char)*r++;
  if(c=='\t') { *w++=0; if(n==cap) return -1; field[n++]=w; }
  else if(c=='\\') { c=(unsigned char)*r++; if(c=='t') *w++='\t'; else if(c=='r') *w++='\r'; else if(c=='n') *w++='\n'; else if(c=='\\') *w++='\\'; else return -1; }
  else { if(c<32) return -1; *w++=(char)c; }
 }
 *w=0; return n;
}
void free_portable_manifest(BackupManifest *m) { ManifestFile *f; ManifestPackage *p; if(!m) return; f=m->first; while(f) { ManifestFile *next=f->next; mem_free(f); f=next; } p=m->pkgs; while(p) { ManifestPackage *next=p->next; mem_free(p); p=next; } mem_free(m); }
BackupManifest *read_portable_manifest(const char *root) {
 unsigned char *data=0; U32 size,pos=0,lineno=0; char path[260]; BackupManifest *m=0; int seen_s=0,seen_o=0,seen_end=0;
 if(!path_join(path,root,"MANIFEST.DSV")||!path_without_reparse(path,0)||!read_bytes(path,&data,&size,MAN_LIMIT)) { report("MANIFEST_MISSING_OR_UNREADABLE",root); return 0; }
 m=mem_alloc(sizeof(*m)); if(!m) goto bad; if(!scopy(m->root,sizeof(m->root),root)) goto bad;
 while(pos<size) {
  U32 start=pos,len; char *f[16]; int n; while(pos<size&&data[pos]!='\r'&&data[pos]!='\n') { if(!data[pos]) goto bad; ++pos; }
  len=pos-start; if(!len||len>8191||seen_end) goto bad; if(pos==size) goto bad;
  data[pos++]=0; if(pos<size&&data[pos]=='\n') ++pos; ++lineno;
  if(lineno==1) { if(!same((char *)data+start,"DS9X\t1")&&!same((char *)data+start,"DS9X\t2")) goto bad; continue; }
  n=split((char *)data+start,f,16); if(n<0) goto bad;
  if(same(f[0],"S")) { if(n!=2||seen_s++||!good_state(english_state(f[1]))||!scopy(m->state,sizeof(m->state),english_state(f[1]))) goto bad; }
  else if(same(f[0],"O")) { if(n!=2||seen_o++||(!same(f[1],"9x-4.0")&&!same(f[1],"9x-4.10")&&!same(f[1],"9x-4.90"))||!scopy(m->os,sizeof(m->os),f[1])) goto bad; }
  else if(same(f[0],"P")) {
   ManifestPackage *p,*old; if(n!=13||!seen_s||!seen_o||m->files||!good_id(f[1])||package_id(m,f[1])||m->packages>=DEVICE_LIMIT) goto bad;
   for(old=m->pkgs;old;old=old->next) if(same(old->key,f[2])) goto bad;
   p=mem_alloc(sizeof(*p)); if(!p) goto bad;
   if(m->lastpkg) m->lastpkg->next=p; else m->pkgs=p; m->lastpkg=p; ++m->packages;
#define GET(member,index) if(!scopy(p->member,sizeof(p->member),f[index])) goto bad
   GET(id,1); GET(key,2); GET(class_name,3); GET(description,4); GET(provider,5); GET(date,6); GET(version,7); GET(inf,8); GET(section,9); GET(hardware,10); if(!scopy(p->state,sizeof(p->state),english_state(f[11]))) goto bad;
#undef GET
   if(!safe_relative(p->key)||(!same(f[12],"ENUM")&&!same(f[12],"CLASS")&&!same(f[12],"CLASSE"))) goto bad;
  } else if(same(f[0],"F")) {
   ManifestFile *entry; U32 bytes,h; char canonical[260]; unsigned i;
   if(n!=5||!seen_s||!seen_o||m->files>=FILE_LIMIT||(!same(f[1],"-")&&!package_id(m,f[1]))||!safe_relative(f[2])||!uint_value(f[3],&bytes)||!good_sha(f[4])) goto bad;
   if(!scopy(canonical,sizeof(canonical),f[2])) goto bad; for(i=0;canonical[i];++i) if(canonical[i]=='/') canonical[i]='\\';
   if(file_path(m,canonical)||same(canonical,"MANIFEST.DSV")||work_marker(canonical)) goto bad;
   if(!same(f[1],"-")&&(!starts(canonical,f[1])||canonical[slen(f[1])]!='\\')) goto bad;
   /* All Dn subtrees must have the corresponding package as owner. */
   { char first[16]; U32 j=0; while(canonical[j]&&canonical[j]!='\\'&&j+1<sizeof(first)) { first[j]=canonical[j]; ++j; } first[j]=0; if(canonical[j]=='\\'&&good_id(first)&&!same(first,f[1])) goto bad; }
   entry=mem_alloc(sizeof(*entry)); if(!entry) goto bad;
   scopy(entry->owner,sizeof(entry->owner),f[1]); scopy(entry->path,sizeof(entry->path),canonical); scopy(entry->sha,sizeof(entry->sha),f[4]); entry->size=bytes;
   if(m->last) m->last->next=entry; else m->first=entry; m->last=entry; ++m->files;
   h=name_hash(canonical); entry->hashnext=m->hash[h]; m->hash[h]=entry;
  } else if(same(f[0],"Z")) { U32 nf,np; if(n!=3||!uint_value(f[1],&nf)||!uint_value(f[2],&np)||nf!=m->files||np!=m->packages) goto bad; seen_end=1; }
  else goto bad;
 }
 if(!seen_end||!seen_s||!seen_o||!m->files) goto bad;
 mem_free(data); return m;
 bad: report("INVALID_MANIFEST",path); mem_free(data); free_portable_manifest(m); return 0;
}
int verify_manifest(BackupManifest *m) {
 ManifestFile *f; ManifestPackage *p; U32 count=0,errors=0; char full[260],sha[65]; int partial=!same(m->state,"COMPLETE");
 for(f=m->first;f&&!g.cancel;f=f->next) { U32 size; if(!path_join(full,m->root,f->path)||!path_without_reparse(full,0)||!sha_file(full,&size,sha)||size!=f->size||!same(sha,f->sha)) { report("FILE_INTEGRITY_FAILED",f->path); ++errors; } }
 if(g.cancel) return EXIT_CANCEL;
 if(!manifest_walk(m->root,"",0,0,&count,m)||count!=m->files) ++errors;
 for(p=m->pkgs;p;p=p->next) {
  char rel[260],folder[260]; if(!same(p->state,"COPIED_UNTESTED")) partial=1;
  if(*p->inf&&path_join(folder,p->id,"PACKAGE")&&path_join(rel,folder,base_name(p->inf))&&!file_path(m,rel)) { report("PACKAGE_MISSING_INF",p->key); if(same(p->state,"COPIED_UNTESTED")) ++errors; else partial=1; }
 }
 if((path_join(full,m->root,"WORKING.TXT")&&is_file(full)) || (path_join(full,m->root,"IN_CORSO.TXT")&&is_file(full))) partial=1;
 if(errors) { notify("Verification failed. Files are missing, changed, unexpected or unreadable."); return EXIT_ERROR; }
 notify(partial?"Integrity verified. The backup is partial, interrupted or requires review.":"Integrity verified. Reinstallation requires a separate test.");
 return g.cancel?EXIT_CANCEL:partial?EXIT_PARTIAL:EXIT_OK;
}
int verify_backup(const char *root) { BackupManifest *m=read_portable_manifest(root); int result; if(!m) return EXIT_ERROR; result=verify_manifest(m); free_portable_manifest(m); return result; }
static ManifestPackage *package_key(BackupManifest *m,const char *key) { ManifestPackage *p; for(p=m->pkgs;p;p=p->next) if(same(p->key,key)) return p; return 0; }
static void diff_row(HANDLE h,const char *kind,const char *key,const char *desc,const char *path) { const char *r[]={kind,key,desc,path}; csv_row(h,r,4); }
int compare_backups(const char *one,const char *two,const char *output) {
 BackupManifest *a=0,*b=0; ManifestPackage *p; ManifestFile *f; HANDLE h=0,summary=0; char path[260]; int va,vb,result=EXIT_ERROR; U32 changes=0,driverchanges=0;
 a=read_portable_manifest(one); b=read_portable_manifest(two); if(!a||!b) goto done;
 va=verify_manifest(a); vb=verify_manifest(b); if(va==EXIT_ERROR||vb==EXIT_ERROR||va==EXIT_CANCEL||vb==EXIT_CANCEL) goto done;
 scopy(g.outbase,sizeof(g.outbase),output); if(!allocate_run(output,"CMP")) goto done;
 if(!path_join(path,g.run,"COMPARE.CSV")) goto done;
 h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(h==INVALID_HANDLE_VALUE) { h=0; goto done; }
 { const char *header[]={"Result","Class_key","Description","Package_relative_file"}; csv_row(h,header,4); }
 for(p=a->pkgs;p;p=p->next) {
  ManifestPackage *q=package_key(b,p->key);
  if(!q) { diff_row(h,"DRIVER_REMOVED",p->key,p->description,""); ++driverchanges; }
  else if(!same(p->hardware,q->hardware)||!same(p->version,q->version)||!same(p->date,q->date)||!same(p->inf,q->inf)||!same(p->section,q->section)||!same(p->provider,q->provider)||!same(p->state,q->state)) { diff_row(h,"DRIVER_CHANGED",q->key,q->description,""); ++driverchanges; }
 }
 for(p=b->pkgs;p;p=p->next) if(!package_key(a,p->key)) { diff_row(h,"DRIVER_ADDED",p->key,p->description,""); ++driverchanges; }
 for(f=a->first;f&&!g.cancel;f=f->next) if(!same(f->owner,"-")) {
  ManifestPackage *pa=package_id(a,f->owner),*pb=pa?package_key(b,pa->key):0; ManifestFile *other=0; char rel[260];
  if(pb&&path_join(rel,pb->id,f->path+slen(f->owner)+1)) other=file_path(b,rel);
  if(other) other->seen=1;
  if(!other) { diff_row(h,"FILE_REMOVED",pa->key,pa->description,f->path+slen(f->owner)+1); ++pa->removed; ++changes; }
  else if(f->size!=other->size||!same(f->sha,other->sha)) { diff_row(h,"FILE_CHANGED",pb->key,pb->description,other->path+slen(other->owner)+1); ++pb->changed; ++changes; }
 }
 for(f=b->first;f&&!g.cancel;f=f->next) if(!same(f->owner,"-")&&!f->seen) { p=package_id(b,f->owner); diff_row(h,"FILE_ADDED",p->key,p->description,f->path+slen(f->owner)+1); ++p->added; ++changes; }
 if(!FlushFileBuffers(h)) { CloseHandle(h); h=0; goto done; } if(!CloseHandle(h)) { h=0; goto done; } h=0;
 if(!path_join(path,g.run,"SUMMARY.CSV")) goto done;
 summary=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(summary==INVALID_HANDLE_VALUE) { summary=0; goto done; }
 { const char *header[]={"Class_key","Description","Hardware_ID","Files_added","Files_removed","Files_changed"}; csv_row(summary,header,6); }
 for(p=b->pkgs;p;p=p->next) { ManifestPackage *old=package_key(a,p->key); char an[16],rn[16],cn[16]; const char *r[]={p->key,p->description,p->hardware,an,rn,cn}; number(p->added,an); number(old?old->removed:0,rn); number(p->changed,cn); csv_row(summary,r,6); }
 for(p=a->pkgs;p;p=p->next) if(!package_key(b,p->key)) { char rn[16]; const char *r[]={p->key,p->description,p->hardware,"0",rn,"0"}; number(p->removed,rn); csv_row(summary,r,6); }
 if(!FlushFileBuffers(summary)) { CloseHandle(summary); summary=0; goto done; } if(!CloseHandle(summary)) { summary=0; goto done; } summary=0;
 if(!g.fatal&&!g.cancel) {
  char name[16],final[260],n[16]; scopy(name,16,"CMP"); number(g.run_id,n); name[3]=(char)('0'+g.run_id/1000); name[4]=(char)('0'+g.run_id/100%10); name[5]=(char)('0'+g.run_id/10%10); name[6]=(char)('0'+g.run_id%10); name[7]=0;
  if(!path_join(path,g.run,"SUMMARY.TXT")) goto done;
  { const char *text="Verified comparison of packages and their files.\r\nPackages are matched by class key. Renumbering can appear as removal and addition.\r\nReports, logs and archival snapshots are excluded. See COMPARE.CSV and SUMMARY.CSV.\r\n"; if(!write_bytes_new(path,text,slen(text))) goto done; }
  result=(va==EXIT_PARTIAL||vb==EXIT_PARTIAL)?EXIT_PARTIAL:(changes||driverchanges)?EXIT_DIFFERENT:EXIT_OK;
  if(!path_join(path,g.run,"STATUS.TXT")||!write_bytes_new(path,result==EXIT_PARTIAL?"PARTIAL_COMPARISON":result==EXIT_DIFFERENT?"DIFFERENCES_FOUND":"NO_DIFFERENCES",slen(result==EXIT_PARTIAL?"PARTIAL_COMPARISON":result==EXIT_DIFFERENT?"DIFFERENCES_FOUND":"NO_DIFFERENCES"))) { result=EXIT_ERROR; goto done; }
  if(!path_join(final,output,name)||!path_join(path,g.run,"WORKING.TXT")||!DeleteFileA(path)) { result=EXIT_ERROR; goto done; }
  if(!MoveFileA(g.run,final)) { const char *text="FINALIZATION FAILED\r\n"; write_bytes_new(path,text,slen(text)); result=EXIT_ERROR; goto done; }
  scopy(g.run,sizeof(g.run),final); scopy(g.result,sizeof(g.result),final);
 }
 done:
 if(h) CloseHandle(h); if(summary) CloseHandle(summary); free_portable_manifest(a); free_portable_manifest(b); return g.cancel?EXIT_CANCEL:g.fatal?EXIT_ERROR:result;
}
