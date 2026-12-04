#ifndef APP_H
#define APP_H
#include "win9x.h"
#include "core.h"
#define APP_VERSION "1.2.0-rc1"
#define MSG_LOG (WM_APP+1)
#define MSG_DONE (WM_APP+2)
#define FILE_LIMIT 60000U
#define DEVICE_LIMIT 4096U
#define DOC_LIMIT 32
#define JOB_LIMIT 1024
#define CLASS_ROOT "System\\CurrentControlSet\\Services\\Class"
typedef struct FileNode { struct FileNode *next,*hashnext; char *base; char path[1]; } FileNode;
typedef struct Association { struct Association *next; char path[768],description[256],hardware[1024]; } Association;
typedef struct Device {
 struct Device *next; U32 id; int linked,selected;
 Association *associations; char class_name[128],hardware[2048],state[64];
 char key[192],description[256],provider[256],infname[260],section[256],date[64],version[64];
} Device;
typedef struct Context {
 HWND window; volatile LONG cancel; int fatal,oom,include_orphans,exit_code,offline,finalizing,preview;
 U32 snapshot_copied,snapshot_failed;
 U32 os_minor,run_id,selected_count; char original_windows[260],result[260];
 char windows[260],system[260],outbase[260],run[260];
 FileNode *files,*hash[2048]; U32 filecount,devicecount,device_done,copied,missing,ambiguous,warnings,requests;
 Device *devices,*last;
 HANDLE log,manifest,inventory,drivers,external_log;
 unsigned char *buffer;
 int current_device,host_compatible;
 char host_windows[260],host_system[260];
} Context;
extern Context g;
extern HANDLE g_heap;
void notify(const char *text);
void report(const char *code,const char *detail);
void report_error(const char *code,const char *detail,DWORD error);
void csv_row(HANDLE file,const char **fields,int n);
int write_text(HANDLE file,const char *text);
int is_file(const char *path);
int is_dir(const char *path);
int make_dirs(const char *path);
int make_parent(const char *path);
int read_registry(HKEY key,const char *name,char *out,DWORD cap);
int normalize_destination(const char *input,char out[260]);
void scan_directory(const char *path,int depth);
FileNode *find_files(const char *name);
U32 name_hash(const char *name);
/* Return 1 copied, 2 existing identical, 0 failure; errors are logged. */
int copy_verified(const char *source,const char *dest,U32 *size,U32 *crc);
void manifest(const char *inf,const char *section,const char *wanted,const char *source,const char *dest,const char *status,U32 size,U32 crc);
Inf *load_inf(const char *path);
void enumerate_devices(void);
void backup_device(Device *device);
DWORD WIN backup_worker(void *unused);
#endif
