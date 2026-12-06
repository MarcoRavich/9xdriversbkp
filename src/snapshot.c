/* Archive only the documented system paths, independent of INF ownership. */
#include "advanced.h"

typedef struct {
 const char *path;
 const char *extensions[7];
 int optional;
} SnapshotDirectory;

/* Each rule covers immediate files only. All paths are relative to the
   Windows tree selected for the job, including for offline sources. */
static const SnapshotDirectory directories[]={
 {"SYSTEM\\IOSUBSYS",{".pdr",".mpd",".vxd",".386",".sys",".min",0},0},
 {"SYSTEM\\VMM32",{".vxd",".386",0},1},
 {"SYSTEM\\DRIVERS",{".sys",0},1},
 {"SYSTEM32\\DRIVERS",{".sys",0},1}
};
static int matches_extension(const char *name,const SnapshotDirectory *rule) {
 const char *dot=0;
 for(const char *p=name;*p;++p) if(*p=='.') dot=p;
 if(!dot || dot==name) return 0;
 for(unsigned i=0;rule->extensions[i];++i) if(same(dot,rule->extensions[i])) return 1;
 return 0;
}

static void snapshot_failure(const char *code,const char *path) {
 report(code,path);
 manifest("","SNAPSHOT",path,"","",code,0,0);
 ++g.snapshot_failed;
}

static void archive_file(const char *relative) {
 char source[260],folder[260],dest[260],message[320];
 U32 size=0,crc=0;
 if(g.cancel || g.fatal) return;
 if(!safe_relative(relative) || !path_join(source,g.windows,relative) ||
    !path_join(folder,g.run,"SNAPSHOT") || !path_join(dest,folder,relative)) {
  snapshot_failure("SNAPSHOT_INVALID_PATH",relative);
  return;
 }
 scopy(message,sizeof(message),"Archiving ");
 scat(message,sizeof(message),relative);
 notify(message);
 if(!copy_verified(source,dest,&size,&crc)) {
  if(g.cancel) manifest("","SNAPSHOT",relative,source,dest,"CANCELLED",0,0);
  else snapshot_failure("SNAPSHOT_FILE_FAILED",relative);
  return;
 }
 ++g.snapshot_copied;
 manifest("","SNAPSHOT",relative,source,dest,"ARCHIVED_VERIFIED",size,crc);
}

/* Optional paths may be absent on a particular edition. Access errors,
   reserved devices, reparse points and unexpected types are reported. */
static int source_present(const char *rel,char full[260],int optional,int directory) {
 if(path_join(full,g.windows,rel) && path_without_reparse(full,1)) {
  DWORD attrs=GetFileAttributesA(full);
  if(attrs==INVALID_FILE_ATTRIBUTES) {
   DWORD err=GetLastError();
   if(optional && (err==ERROR_PATH_NOT_FOUND || err==ERROR_FILE_NOT_FOUND)) return 0;
  } else if(!(attrs&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE)) &&
            !!(attrs&FILE_ATTRIBUTE_DIRECTORY)==directory) return 1;
 }
 snapshot_failure(directory?"SNAPSHOT_DIRECTORY_UNAVAILABLE":"SNAPSHOT_FILE_UNAVAILABLE",rel);
 return 0;
}

static void archive_directory(const SnapshotDirectory *rule) {
 char dir[260],mask[260],file[260];
 WIN32_FIND_DATAA fd;
 HANDLE search;
 DWORD error;
 if(!source_present(rule->path,dir,rule->optional,1)) return;
 if(!path_join(mask,dir,"*")) { snapshot_failure("SNAPSHOT_INVALID_PATH",rule->path); return; }
 search=FindFirstFileA(mask,&fd);
 if(search==INVALID_HANDLE_VALUE) {
  if(GetLastError()!=ERROR_FILE_NOT_FOUND) snapshot_failure("SNAPSHOT_ENUM_FAILED",rule->path);
  return;
 }
 do {
  if(g.cancel || g.fatal) break;
  if(!matches_extension(fd.cFileName,rule)) continue;
  if(!path_join(file,rule->path,fd.cFileName)) {
   snapshot_failure("SNAPSHOT_INVALID_PATH",fd.cFileName);
   continue;
  }
  if(fd.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE)) {
   snapshot_failure("SNAPSHOT_SPECIAL_FILE_SKIPPED",file);
   continue;
  }
  if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)) archive_file(file);
 } while(FindNextFileA(search,&fd));
 error=GetLastError();
 FindClose(search);
 if(!g.cancel && !g.fatal && error!=ERROR_NO_MORE_FILES) snapshot_failure("SNAPSHOT_ENUM_FAILED",rule->path);
}

void archive_snapshot(void) {
 static const char *const configs[]={"SYSTEM.INI","WIN.INI","PROTOCOL.INI"};
 char full[260];
 unsigned i;
 g.current_device=0;
 archive_file("SYSTEM\\VMM32.VXD");
 for(i=0;i<sizeof(directories)/sizeof(directories[0]) && !g.cancel && !g.fatal;++i)
  archive_directory(&directories[i]);
 if(opt.snapshot!=SNAPSHOT_WITH_INI) return;
 for(i=0;i<sizeof(configs)/sizeof(configs[0]) && !g.cancel && !g.fatal;++i)
  if(source_present(configs[i],full,1,0)) archive_file(configs[i]);
}
