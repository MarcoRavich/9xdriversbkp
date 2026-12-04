/* Local media index and a built-in CAB (stored/MSZIP) reader. No external tools. */
#include "advanced.h"
#define MEDIA_LIMIT 60000U
#define CAB_LIMIT (512U*1024U*1024U)
typedef struct Media { struct Media *next,*hashnext; char path[260],rel[260]; int cab; } Media;
static Media *allmedia,*mediahash[2048]; static U32 mediacount,recovery;
typedef struct Folder { U32 offset,blocks,method; } Folder;
typedef struct Cab { HANDLE file; U32 length,filetable,files,folders,flags,reserved; Folder folder[256]; } Cab;
static U32 word(const unsigned char *p) { return p[0]|((U32)p[1]<<8); }
static U32 dword(const unsigned char *p) { return word(p)|(word(p+2)<<16); }
static int at(Cab *c,U32 offset,void *out,U32 n) { DWORD got; if(offset>c->length||n>c->length-offset||SetFilePointer(c->file,(LONG)offset,0,FILE_BEGIN)!=offset) return 0; return ReadFile(c->file,out,n,&got,0)&&got==n; }
static int cstring(Cab *c,U32 *pos,char out[260]) { U32 i; for(i=0;i<260;++i) { if(!at(c,*pos,out+i,1)) return 0; ++*pos; if(!out[i]) return 1; } return 0; }
static int open_cab(Cab *c,const char *path) {
 unsigned char h[40],f[8]; DWORD high=0; U32 offset,i,resfolder=0; char ignore[260]; memset(c,0,sizeof(*c));
 c->file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0); if(c->file==INVALID_HANDLE_VALUE) { c->file=0; return 0; }
 c->length=GetFileSize(c->file,&high); if(high||c->length<36||c->length>CAB_LIMIT||!at(c,0,h,36)) goto bad;
 if(h[0]!='M'||h[1]!='S'||h[2]!='C'||h[3]!='F'||h[24]!=3||h[25]!=1) goto bad;
 if(dword(h+8)>c->length||dword(h+8)<36) goto bad; c->length=dword(h+8);
 c->filetable=dword(h+16); c->folders=word(h+26); c->files=word(h+28); c->flags=word(h+30);
 if(!c->folders||c->folders>256||c->files>60000||(c->flags&~7U)) goto bad; offset=36;
 if(c->flags&4) { if(!at(c,offset,h,4)) goto bad; offset+=4+word(h); resfolder=h[2]; c->reserved=h[3]; if(offset>c->length) goto bad; }
 if(c->flags&1) { if(!cstring(c,&offset,ignore)||!cstring(c,&offset,ignore)) goto bad; }
 if(c->flags&2) { if(!cstring(c,&offset,ignore)||!cstring(c,&offset,ignore)) goto bad; }
 for(i=0;i<c->folders;++i) { if(!at(c,offset,f,8)) goto bad; c->folder[i].offset=dword(f); c->folder[i].blocks=word(f+4); c->folder[i].method=word(f+6); offset+=8+resfolder; if(offset>c->length||c->folder[i].offset>c->length) goto bad; }
 if(c->filetable<offset||c->filetable>c->length) goto bad; return 1;
 bad: CloseHandle(c->file); c->file=0; return 0;
}
static void add_media(const char *path,const char *rel,int cab) {
 Media *m; U32 h; if(mediacount>=MEDIA_LIMIT) { report("LIMITE_SUPPORTI",path); g.fatal=1; return; }
 if(!safe_relative(rel)||slen(path)>=260) { report("SUPPORTO_PERCORSO_NON_VALIDO",rel); return; }
 h=name_hash(base_name(rel)); for(m=mediahash[h];m;m=m->hashnext) if(m->cab==cab&&same(m->path,path)&&same(m->rel,rel)) return;
 m=mem_alloc(sizeof(*m)); if(!m) return; scopy(m->path,sizeof(m->path),path); scopy(m->rel,sizeof(m->rel),rel); m->cab=cab;
 m->next=allmedia; allmedia=m; m->hashnext=mediahash[h]; mediahash[h]=m; ++mediacount;
}
void cab_index(const char *path) {
 Cab *c=mem_alloc(sizeof(*c)); unsigned char file[16]; U32 pos,i; char name[260];
 if(!c) return; if(!open_cab(c,path)) { report("CAB_NON_LEGGIBILE",path); mem_free(c); return; }
 pos=c->filetable;
 for(i=0;i<c->files&&!g.cancel&&!g.fatal;++i) {
  if(!at(c,pos,file,16)) { report("CAB_INDICE_DANNEGGIATO",path); break; } pos+=16;
  if(!cstring(c,&pos,name)) { report("CAB_NOME_NON_VALIDO",path); break; }
  if(word(file+14)&0x80) { report("CAB_NOME_UTF8_NON_SUPPORTATO",name); continue; }
  if(dword(file)>128U*1024U*1024U||dword(file+4)>CAB_LIMIT-dword(file)) { report("CAB_FILE_TROPPO_GRANDE",name); continue; }
  add_media(path,name,1);
 }
 CloseHandle(c->file); mem_free(c);
}
static U32 checksum(const unsigned char *p,U32 n) { U32 c=0; while(n>=4) { c^=dword(p); p+=4; n-=4; } if(n==3) c^=((U32)p[0]<<16)|((U32)p[1]<<8)|p[2]; else if(n==2) c^=((U32)p[0]<<8)|p[1]; else if(n) c^=*p; return c; }
int cab_extract_file(const char *path,const char *member,const char *dest) {
 Cab *c=mem_alloc(sizeof(*c)); unsigned char fh[16],dh[8],*compressed=0,*uncompressed=0,*window=0; U32 pos=0,i,folder=0,offset=0,length=0,found=0,total=0,written=0; HANDLE out=0; SHA256 digest; char actual[65],expected[65]; int ok=0,created=0;
 if(!c) return 0; if(!safe_relative(member)||!open_cab(c,path)) goto done;
 pos=c->filetable;
 for(i=0;i<c->files;++i) { char name[260]; if(!at(c,pos,fh,16)) goto done; pos+=16; if(!cstring(c,&pos,name)) goto done; if(same(name,member)) { ++found; folder=word(fh+8); offset=dword(fh+4); length=dword(fh); if(word(fh+14)&0x80) goto done; } }
 if(found!=1||length>128U*1024U*1024U||offset>CAB_LIMIT-length) goto done;
 if((c->flags&3)||folder>=c->folders||(c->folder[folder].method!=0&&c->folder[folder].method!=1)) { report("CAB_FORMATO_O_MULTIVOLUME_NON_SUPPORTATO",path); goto done; }
 if(is_file(dest)||!make_parent(dest)) goto done;
 compressed=mem_alloc(39200); uncompressed=mem_alloc(32768); window=mem_alloc(32768); if(!compressed||!uncompressed||!window) goto done;
 out=CreateFileA(dest,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(out==INVALID_HANDLE_VALUE) { out=0; goto done; }
 created=1; sha_init(&digest); pos=c->folder[folder].offset;
 for(i=0;i<c->folder[folder].blocks&&written<length&&!g.cancel;++i) {
  U32 packed,unpacked,oldtotal=total,begin,end,check; DWORD n;
  if(!at(c,pos,dh,8)) goto done; check=dword(dh); packed=word(dh+4); unpacked=word(dh+6);
  if(!unpacked||unpacked>32768||packed>38912||packed+4+c->reserved>39200||total>CAB_LIMIT-unpacked||!at(c,pos+4,compressed,packed+4+c->reserved)) goto done;
  /* CAB checksums cover header/reserve and payload as separate segments. */
  if(check&&(checksum(compressed,4+c->reserved)^checksum(compressed+4+c->reserved,packed))!=check) { report("CAB_CHECKSUM_FALLITO",member); goto done; }
  if(!c->folder[folder].method) { U32 j; if(packed!=unpacked) goto done; memcpy(uncompressed,compressed+4+c->reserved,unpacked); for(j=0;j<unpacked;++j) window[total++&32767]=uncompressed[j]; }
  else { unsigned char *data=compressed+4+c->reserved; if(packed<2||data[0]!='C'||data[1]!='K'||!inflate_raw(data+2,packed-2,window,&total,uncompressed,unpacked)) goto done; }
  begin=offset>oldtotal?offset-oldtotal:0; end=offset+length<total?offset+length-oldtotal:unpacked;
  if(begin<end&&begin<unpacked) { U32 amount=end-begin; if(amount>length-written||!WriteFile(out,uncompressed+begin,amount,&n,0)||n!=amount) goto done; sha_update(&digest,uncompressed+begin,amount); written+=amount; }
  pos+=8+c->reserved+packed;
 }
 if(g.cancel||written!=length||!FlushFileBuffers(out)) goto done;
 if(!CloseHandle(out)) { out=0; goto done; } out=0;
 sha_finish(&digest,expected);
 { U32 size; if(!sha_file(dest,&size,actual)||size!=length||!same(actual,expected)) goto done; }
 ok=1;
 done: if(out) CloseHandle(out); if(!ok&&created) DeleteFileA(dest);
 if(c&&c->file) CloseHandle(c->file); mem_free(compressed); mem_free(uncompressed); mem_free(window); mem_free(c); return ok;
}
static void scan_media(const char *root,const char *dir,int depth) {
 WIN32_FIND_DATAA fd; HANDLE h; char mask[260],full[260]; DWORD error;
 if(g.cancel||g.fatal) return; if(depth>32) { report("SUPPORTO_TROPPO_PROFONDO",dir); return; } if(!path_join(mask,dir,"*")) { report("SUPPORTO_PERCORSO_LUNGO",dir); return; }
 h=FindFirstFileA(mask,&fd); if(h==INVALID_HANDLE_VALUE) { if(GetLastError()!=ERROR_FILE_NOT_FOUND) report_error("SUPPORTO_NON_LEGGIBILE",dir,GetLastError()); return; }
 do {
  U32 len; if(g.cancel||g.fatal) break;
  if(same(fd.cFileName,".")||same(fd.cFileName,"..")) continue;
  if(!path_join(full,dir,fd.cFileName)) { report("SUPPORTO_PERCORSO_LUNGO",dir); continue; }
  if(path_inside(full,g.outbase)) continue;
  if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) { report("SUPPORTO_REPARSE",full); continue; }
  if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) { scan_media(root,full,depth+1); continue; }
  len=slen(fd.cFileName); if(len>4&&same(fd.cFileName+len-4,".CAB")) cab_index(full);
  else { const char *relative=full+slen(root); if(*relative=='\\') ++relative; add_media(full,relative,0); }
 } while(FindNextFileA(h,&fd));
 error=GetLastError(); FindClose(h); if(!g.cancel&&!g.fatal&&error!=ERROR_NO_MORE_FILES) report_error("SUPPORTO_ENUMERAZIONE",dir,error);
}
void media_index(void) { int i; for(i=0;i<opt.media_count&&!g.cancel&&!g.fatal;++i) { notify(opt.media[i]); scan_media(opt.media[i],opt.media[i],0); } }
void media_close(void) { Media *m=allmedia; while(m) { Media *n=m->next; mem_free(m); m=n; } allmedia=0; memset(mediahash,0,sizeof(mediahash)); mediacount=0; recovery=0; }
int media_recover(const char *layout,const char *name,char out[260]) {
 Media *m,*first=0; U32 count=0,exact=0,numbered=0; char saved[260],refsha[65],candidate[260],group[64],n[16]; int ambiguous=0;
 if(!safe_relative(name)||base_name(name)!=name) return 0;
 for(m=mediahash[name_hash(name)];m;m=m->hashnext) if(same(base_name(m->rel),name)) { if(same(m->rel,layout)) ++exact; ++count; }
 if(!count) return 0;
 { char base[260],reserved[260]; if(!path_join(base,g.run,"RECUPERO")||!make_dirs(base)) return -1;
  for(;;) { if(++recovery>MEDIA_LIMIT) return -1; number(recovery,n); scopy(group,sizeof(group),"RECUPERO\\R"); scat(group,sizeof(group),n); if(!path_join(reserved,g.run,group)) return -1;
   if(CreateDirectoryA(reserved,0)) break; if(GetLastError()!=ERROR_ALREADY_EXISTS) return -1;
  }
 }
 for(m=mediahash[name_hash(name)];m&&!g.cancel&&!g.fatal;m=m->hashnext) if(same(base_name(m->rel),name)&&(!exact||same(m->rel,layout))) {
  char folder[260],rel[260],suffix[32],sha[65]; U32 size,crc; int copied;
  number(++numbered,n); scopy(suffix,sizeof(suffix),"C"); scat(suffix,sizeof(suffix),n);
  if(!path_join(rel,group,suffix)||!path_join(folder,g.run,rel)||!path_join(candidate,folder,name)) return -1;
  if(m->cab) copied=cab_extract_file(m->path,m->rel,candidate); else copied=copy_verified(m->path,candidate,&size,&crc);
  if(!copied) { report("RECUPERO_SUPPORTO_FALLITO",m->path); ambiguous=1; continue; }
  if(!sha_file(candidate,&size,sha)) { ambiguous=1; continue; }
  { const char *row[]={m->cab?"CAB":"FILE",m->path,m->rel,rel,sha}; char reportpath[260]; HANDLE log;
   scat(suffix,sizeof(suffix),".CSV"); if(path_join(reportpath,g.run,group)&&path_join(folder,reportpath,suffix)) { log=CreateFileA(folder,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(log!=INVALID_HANDLE_VALUE) { csv_row(log,row,5); CloseHandle(log); } else g.fatal=1; }
  }
  if(!first) { first=m; scopy(saved,sizeof(saved),candidate); scopy(refsha,sizeof(refsha),sha); }
  else if(!same(refsha,sha)) ambiguous=1;
 }
 if(g.cancel||g.fatal||!first) return -1;
 if(ambiguous) { ++g.ambiguous; report("SUPPORTI_AMBIGUI",name); return -1; }
 if(!exact) report("SUPPORTO_RICERCA_PER_NOME",name); scopy(out,260,saved); return 1;
}
