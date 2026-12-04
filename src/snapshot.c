/* Archive only the documented system paths, independent of INF ownership. */
#include "advanced.h"

static int driver_extension(const char *name) {
 U32 n=slen(name);
 if(n<5) return 0;
 return same(name+n-4,".pdr") || same(name+n-4,".mpd") || same(name+n-4,".vxd");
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

void archive_snapshot(void) {
 const char *relative="SYSTEM\\IOSUBSYS";
 char dir[260],mask[260],file[260];
 WIN32_FIND_DATAA fd;
 HANDLE search;
 DWORD error;
 g.current_device=0;
 archive_file("SYSTEM\\VMM32.VXD");
 if(g.cancel || g.fatal) return;
 if(!path_join(dir,g.windows,relative) || !path_without_reparse(dir,0) ||
    !is_dir(dir) || !path_join(mask,dir,"*")) {
  snapshot_failure("SNAPSHOT_DIRECTORY_UNAVAILABLE",relative);
  return;
 }
 search=FindFirstFileA(mask,&fd);
 if(search==INVALID_HANDLE_VALUE) {
  if(GetLastError()!=ERROR_FILE_NOT_FOUND) snapshot_failure("SNAPSHOT_ENUM_FAILED",relative);
  return;
 }
 do {
  if(g.cancel || g.fatal) break;
  if(!driver_extension(fd.cFileName)) continue;
  if(!path_join(file,relative,fd.cFileName)) {
   snapshot_failure("SNAPSHOT_INVALID_PATH",fd.cFileName);
   continue;
  }
  if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) {
   snapshot_failure("SNAPSHOT_REPARSE_SKIPPED",file);
   continue;
  }
  if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)) archive_file(file);
 } while(FindNextFileA(search,&fd));
 error=GetLastError();
 FindClose(search);
 if(!g.cancel && !g.fatal && error!=ERROR_NO_MORE_FILES)
  snapshot_failure("SNAPSHOT_ENUM_FAILED",relative);
}
