#include "advanced.h"
static HANDLE new_output(const char *name) { char path[260]; HANDLE h; if(!path_join(path,g.run,name)) { g.fatal=1; return 0; } h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(h==INVALID_HANDLE_VALUE) { report_error("REPORT_CREATE_FAILED",path,GetLastError()); g.fatal=1; return 0; } return h; }
static void key_number(HANDLE file,const char *label,U32 value) { char n[16]; number(value,n); write_text(file,label); write_text(file,n); write_text(file,"\r\n"); }
static void timestamp(HANDLE h) { SYSTEMTIME t; char n[16]; GetLocalTime(&t); number(t.wYear,n); write_text(h,n); write_text(h,"-"); number(t.wMonth,n); write_text(h,n); write_text(h,"-"); number(t.wDay,n); write_text(h,n); write_text(h," "); number(t.wHour,n); write_text(h,n); write_text(h,":"); number(t.wMinute,n); write_text(h,n); write_text(h,":"); number(t.wSecond,n); write_text(h,n); write_text(h," (local time)\r\n"); }
static void close_output(HANDLE *h) { if(*h) { if(!FlushFileBuffers(*h)) g.fatal=1; if(!CloseHandle(*h)) g.fatal=1; *h=0; } }
DWORD WIN backup_worker(void *unused) {
 Device *d; char n[16],text[512]; HANDLE readme=0,summary=0; const char *state,*prefix; (void)unused;
 const char *manifest_header[]={"Driver_ID","INF","Section","Installed_name","Source","Backup_path","Result","Bytes","CRC32"};
 const char *driver_header[]={"Driver_ID","Class_key","Description","Reported_manufacturer","Date","Version","INF","Install_section","Origin","Result","Relative_folder"};
 notify("Creating the WRKnnnn working folder...");
 g.buffer=mem_alloc(16384); if(!g.buffer) goto done;
 if(!allocate_run(g.outbase,"BAK")) { g.fatal=1; report("BACKUP_CREATE_FAILED",g.outbase); goto done; }
 g.log=new_output("LOG.TXT"); if(!g.log) goto done;
 write_text(g.log,"9xdriversbkp " APP_VERSION " - started: "); timestamp(g.log);
 report("INFO","Best-effort recovery. Reinstallation must be tested separately.");
 g.manifest=new_output("FILES.CSV"); g.inventory=new_output("DEVICES.CSV"); g.drivers=new_output("DRIVERS.CSV");
 if(g.fatal) goto done; csv_row(g.manifest,manifest_header,9); csv_row(g.drivers,driver_header,11);
 readme=new_output("README.TXT"); if(!readme) goto done;
 write_text(readme,
 "9xdriversbkp " APP_VERSION " - Windows 95/98/Me driver recovery\r\n"
 "Read STATUS.TXT, SUMMARY.TXT, DRIVERS.CSV, FILES.CSV and LOG.TXT.\r\n"
 "MANIFEST.DSV lists relative paths, sizes and SHA-256 digests. A WRK folder,\r\n"
 "a WORKING.TXT marker or a missing manifest indicates unfinished work.\r\n"
 "Dn\\PACKAGE holds reconstructed packages. AMBIG holds unresolved candidates.\r\n"
 "RECOVERY holds installation media files, which may differ from installed versions.\r\n"
 "SNAPSHOT, when requested, holds archival copies outside all driver packages.\r\n"
 "Use /verify to check integrity, and /prepare to stage files for manual installation.\r\n"
 "Test installation on a disposable clone with matching hardware and OS.\r\n"
 "Hashes do not authenticate the publisher. Inventories may contain serial numbers.\r\n");
 close_output(&readme);
 if(!g.devices&&!g.cancel) { notify("Reading Enum associations and driver classes..."); enumerate_devices(); enrich_devices(); apply_filters(); }
 else { g.selected_count=0; for(d=g.devices;d;d=d->next) if(d->selected) ++g.selected_count; }
 write_inventory();
 if(!g.cancel&&!g.fatal&&!g.selected_count) { report("NO_DRIVERS_SELECTED","No driver entries match the selection or filters."); g.fatal=1; }
 if(g.cancel||g.fatal) goto done;
 number(g.selected_count,n); scopy(text,sizeof(text),"Selected driver entries: "); scat(text,sizeof(text),n); notify(text);
 notify("Indexing files in the Windows folder..."); scan_directory(g.windows,0);
 if(opt.media_count) { notify("Indexing installation media and CABs..."); media_index(); }
 number(g.filecount,n); scopy(text,sizeof(text),"Indexed Windows files: "); scat(text,sizeof(text),n); notify(text);
 for(d=g.devices;d&&!g.cancel&&!g.fatal;d=d->next) if(d->selected) backup_device(d);
 if(opt.snapshot && !g.cancel && !g.fatal) archive_snapshot();
 done:
 g.current_device=0;
 if(*g.run&&g.log) {
  summary=new_output("SUMMARY.TXT");
  if(summary) {
   const char *description=g.cancel?"CANCELLED BY USER":g.fatal?"ERROR - INCOMPLETE BACKUP":(g.missing||g.ambiguous)?"FINISHED WITH MISSING OR AMBIGUOUS ITEMS":g.warnings?"FINISHED WITH WARNINGS":"FINISHED - REINSTALLATION UNTESTED";
   write_text(summary,"9xdriversbkp " APP_VERSION "\r\nStatus: "); write_text(summary,description); write_text(summary,"\r\nFinished: "); timestamp(summary);
   write_text(summary,"Inventory backup paths are relative to this folder.\r\n");
   key_number(summary,"Driver entries found: ",g.devicecount); key_number(summary,"Entries selected: ",g.selected_count); key_number(summary,"Entries processed: ",g.device_done);
   key_number(summary,"Files indexed: ",g.filecount); key_number(summary,"CopyFiles requests: ",g.requests); key_number(summary,"Files copied and verified: ",g.copied);
   if(opt.snapshot) {
    key_number(summary,"Snapshot files archived: ",g.snapshot_copied);
    key_number(summary,"Snapshot failures or exclusions: ",g.snapshot_failed);
   }
   key_number(summary,"Missing items or errors: ",g.missing); key_number(summary,"Ambiguous requests: ",g.ambiguous); key_number(summary,"Warnings: ",g.warnings);
   write_text(summary,"\r\nRead the inventories and LOG.TXT. Test reinstallation separately.\r\n");
  }
  close_output(&summary); report("INFO","Copy phase finished. Computing manifest hashes.");
 }
 close_output(&readme); close_output(&g.manifest); close_output(&g.inventory); close_output(&g.drivers); close_output(&g.log);
 state=g.cancel?"CANCELLED":g.fatal?"ERROR":(g.missing||g.ambiguous||g.warnings)?"PARTIAL":"COMPLETE";
 for(d=g.devices;d;d=d->next) if(d->selected&&!same(d->state,"COPIED_UNTESTED")&&same(state,"COMPLETE")) state="PARTIAL";
 prefix=same(state,"COMPLETE")?"BAK":same(state,"PARTIAL")?"PAR":same(state,"CANCELLED")?"INT":"ERR";
 if(*g.run&&g.run_id&&!finalize_run(state,prefix)) { g.fatal=1; notify("Finalization failed. The incomplete WRK folder was retained."); }
 g.exit_code=g.cancel?EXIT_CANCEL:g.fatal?EXIT_ERROR:same(state,"COMPLETE")?EXIT_OK:EXIT_PARTIAL;
 finish_resources();
 return (DWORD)g.exit_code;
}
