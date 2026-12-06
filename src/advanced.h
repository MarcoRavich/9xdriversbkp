#ifndef ADVANCED_H
#define ADVANCED_H
#include "app.h"
#include "sha256.h"
#define EXIT_OK 0
#define EXIT_DIFFERENT 1
#define EXIT_PARTIAL 2
#define EXIT_ERROR 3
#define EXIT_CANCEL 4
#define EXIT_USAGE 5
#define EXIT_PLATFORM 6
#define MAX_MEDIA 8
#define OP_BACKUP 0
#define OP_LIST 1
#define OP_VERIFY 2
#define OP_COMPARE 3
#define OP_PREPARE 4
#define OP_HELP 5
enum SnapshotMode { SNAPSHOT_OFF, SNAPSHOT_DRIVERS, SNAPSHOT_WITH_INI };
typedef struct Options {
 int snapshot,operation,cli,orphans,exclude_microsoft,allow_partial,offline_minor;
 char out[260],input[260],other[260],log[260],offline[260],registry[260],original[260];
 char class_filter[128],provider_filter[256],ids[24576];
 char media[MAX_MEDIA][260]; int media_count;
} Options;
extern Options opt;
typedef struct ManifestFile { struct ManifestFile *next,*hashnext; char owner[16],path[260],sha[65]; U32 size; int seen; } ManifestFile;
typedef struct ManifestPackage { struct ManifestPackage *next; int linked; char id[16],key[192],class_name[128],description[256],provider[256],date[64],version[64],inf[260],section[256],hardware[2048],state[64]; U32 added,removed,changed; } ManifestPackage;
typedef struct BackupManifest { char state[32],root[260],os[32]; U32 files,packages; ManifestFile *first,*last,*hash[2048]; ManifestPackage *pkgs,*lastpkg; } BackupManifest;
int parse_options(const char *command,Options *out,char *error,U32 cap);
int execute_operation(void);
const char *cli_help(void);
int sha_file(const char *path,U32 *size,char hex[65]);
int read_bytes(const char *path,unsigned char **bytes,U32 *size,U32 limit);
int write_bytes_new(const char *path,const void *data,U32 size);
void archive_snapshot(void);
int path_without_reparse(const char *path,int allow_missing);
int path_inside(const char *path,const char *root);
int protected_path(const char *path,const char *root);
int validate_input_dir(const char *input,char out[260]);
void release_devices(void);
void release_files(void);
void apply_filters(void);
void write_inventory(void);
void enrich_devices(void);
void attach_hardware(Device *,const char *,const char *,const char *);
Device *device_add(const char *,const char *,int);
HANDLE create_report(const char *name);
int close_report(HANDLE *handle);
int allocate_run(const char *base);
int finalize_run(const char *state,const char *prefix,int with_manifest);
int write_portable_manifest(const char *state);
BackupManifest *read_portable_manifest(const char *root);
int load_manifest_selection(const BackupManifest *m);
void free_portable_manifest(BackupManifest *m);
int verify_manifest(BackupManifest *m);
int verify_backup(const char *root);
int compare_backups(const char *one,const char *two,const char *output);
int prepare_restore(const char *root,const char *dest);
void portable_package(Device *d,const char *state);
void finish_resources(void);
int offline_open(const char *file);
void offline_close(void);
LONG reg_open(HKEY,const char *,DWORD,DWORD,HKEY *);
LONG reg_close(HKEY);
LONG reg_enum(HKEY,DWORD,char *,DWORD);
LONG reg_query(HKEY,const char *,DWORD *,DWORD *,BYTE *,DWORD *);
int remap_offline(const char *,char out[260]);
void media_index(void);
void media_close(void);
/* Returns 1 recovered, 0 absent, -1 ambiguous/error. Produces a retained file. */
int media_recover(const char *layout,const char *name,char out[260]);
int inflate_raw(const unsigned char *,U32,unsigned char window[32768],U32 *total,unsigned char *out,U32 expected);
int cab_extract_file(const char *cab,const char *member,const char *dest);
void cab_index(const char *path);
#endif
