#include "advanced.h"
static HINSTANCE instance; static HGDIOBJ font;
static HWND window,modebox,inputa,inputb,output,aclass,aprovider,listbox,logedit,statuslabel;
static HWND go,stop,scan,advanced,apply,allbutton,nonebutton,detailbutton,browsea,browseb,browseout;
static int busy,comready,preview_job,preview_mode; static U32 hostminor;
static Device *visible[DEVICE_LIMIT]; static U32 visible_count;
#define ID_GO 100
#define ID_STOP 101
#define ID_SCAN 102
#define ID_MODE 103
#define ID_ADVANCED 104
#define ID_APPLY 105
#define ID_ALL 106
#define ID_NONE 107
#define ID_DETAILS 108
#define ID_HELP 109
#define ID_EXIT 110
#define ID_BROWSEA 111
#define ID_BROWSEB 112
#define ID_BROWSEOUT 113
#define ID_LIST 114
#define ID_INPUTA 115
#define LB_ADDSTRING 0x180
#define LB_RESETCONTENT 0x184
#define LB_SETSEL 0x185
#define LB_GETSEL 0x187
#define LB_GETCARETINDEX 0x19f
#define LB_SETHORIZONTALEXTENT 0x194
#define CB_ADDSTRING 0x143
#define CB_GETCURSEL 0x147
#define CB_SETCURSEL 0x14e
#define CBS_DROPDOWNLIST 3
#define LBS_NOTIFY 1
#define LBS_EXTENDEDSEL 0x800
#define LBS_NOINTEGRALHEIGHT 0x100
#define HIWORD(v) ((WORD)(((WPARAM)(v)>>16)&0xffff))
static HWND ctl(HWND parent,const char *cls,const char *text,DWORD style,int x,int y,int w,int h,int id) {
 HWND c=CreateWindowExA((same(cls,"EDIT")||same(cls,"LISTBOX"))?WS_EX_CLIENTEDGE:0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,(HMENU)(WPARAM)id,instance,0);
 if(c) SendMessageA(c,WM_SETFONT,(WPARAM)font,1); return c;
}
static int mode(void) { int n=(int)SendMessageA(modebox,CB_GETCURSEL,0,0); return n==1?OP_VERIFY:n==2?OP_COMPARE:n==3?OP_PREPARE:n==4?OP_LIST:OP_BACKUP; }
static void ui_busy(int value) {
 int operation=mode(),selectable=operation==OP_BACKUP||operation==OP_LIST||operation==OP_PREPARE; busy=value;
 EnableWindow(go,!value); EnableWindow(stop,value); EnableWindow(scan,!value&&selectable);
 EnableWindow(inputa,!value&&(operation==OP_VERIFY||operation==OP_COMPARE||operation==OP_PREPARE)); EnableWindow(browsea,!value&&(operation==OP_VERIFY||operation==OP_COMPARE||operation==OP_PREPARE));
 EnableWindow(inputb,!value&&operation==OP_COMPARE); EnableWindow(browseb,!value&&operation==OP_COMPARE);
 EnableWindow(output,!value&&operation!=OP_VERIFY); EnableWindow(browseout,!value&&operation!=OP_VERIFY);
 EnableWindow(aclass,!value&&selectable); EnableWindow(aprovider,!value&&selectable); EnableWindow(apply,!value&&selectable); EnableWindow(listbox,!value&&selectable);
 EnableWindow(allbutton,!value&&selectable); EnableWindow(nonebutton,!value&&selectable); EnableWindow(detailbutton,!value&&selectable);
 EnableWindow(modebox,!value); EnableWindow(advanced,!value);
}
static void clear_preview(void) {
 release_devices(); offline_close(); g.devicecount=0; g.selected_count=0; visible_count=0; memset(visible,0,sizeof(visible));
 if(listbox) SendMessageA(listbox,LB_RESETCONTENT,0,0);
 scopy(g.windows,sizeof(g.windows),g.host_windows); scopy(g.system,sizeof(g.system),g.host_system); g.os_minor=hostminor;
}
static int WIN browse_callback(HWND w,UINT msg,LPARAM value,LPARAM data) { (void)value; if(msg==BFFM_INITIALIZED&&data) SendMessageA(w,BFFM_SETSELECTIONA,1,data); return 0; }
static void browse_to(HWND owner,HWND edit) {
 BROWSEINFOA bi; char display[260],path[260],initial[260]; void *id;
 if(!comready) { MessageBoxA(owner,"Type the path. The folder picker is unavailable.","9xdriversbkp",MB_OK|MB_ICONWARNING); return; }
 GetWindowTextA(edit,initial,sizeof(initial)); memset(&bi,0,sizeof(bi)); bi.hwndOwner=owner; bi.pszDisplayName=display; bi.lpszTitle="Select a folder"; bi.ulFlags=BIF_RETURNONLYFSDIRS; bi.lpfn=browse_callback; bi.lParam=(LPARAM)initial;
 id=SHBrowseForFolderA(&bi); if(id) { if(SHGetPathFromIDListA(id,path)) SetWindowTextA(edit,path); CoTaskMemFree(id); }
}
static void populate(void) {
 Device *d; char line[1200],id[16],count[16],text[160]; visible_count=0; SendMessageA(listbox,LB_RESETCONTENT,0,0);
 for(d=g.devices;d;d=d->next) if(d->selected&&visible_count<DEVICE_LIMIT) {
  number(d->id,id); scopy(line,sizeof(line),id); scat(line,sizeof(line)," | "); scat(line,sizeof(line),d->class_name); scat(line,sizeof(line)," | "); scat(line,sizeof(line),d->description); scat(line,sizeof(line)," | "); scat(line,sizeof(line),d->provider); scat(line,sizeof(line)," | "); scat(line,sizeof(line),d->version);
  if(SendMessageA(listbox,LB_ADDSTRING,0,(LPARAM)line)<0) { g.fatal=1; break; }
  visible[visible_count]=d; SendMessageA(listbox,LB_SETSEL,1,(LPARAM)visible_count); ++visible_count;
 }
 SendMessageA(listbox,LB_SETHORIZONTALEXTENT,2000,0); number(visible_count,count); scopy(text,sizeof(text),"Visible entries selected: "); scat(text,sizeof(text),count); scat(text,sizeof(text),". Use Ctrl+click or Shift+click to change the selection."); SetWindowTextA(statuslabel,text);
}
static void filter(void) { GetWindowTextA(aclass,opt.class_filter,sizeof(opt.class_filter)); GetWindowTextA(aprovider,opt.provider_filter,sizeof(opt.provider_filter)); opt.ids[0]=0; apply_filters(); populate(); }
static int collect_selection(void) {
 U32 i; Device *d; char n[16]; opt.ids[0]=0; for(d=g.devices;d;d=d->next) d->selected=0;
 for(i=0;i<visible_count;++i) if(SendMessageA(listbox,LB_GETSEL,i,0)>0) {
  d=visible[i]; if((*opt.class_filter&&!contains(d->class_name,opt.class_filter))||(*opt.provider_filter&&!contains(d->provider,opt.provider_filter))||(opt.exclude_microsoft&&contains(d->provider,"Microsoft"))) continue;
  d->selected=1; number(d->id,n); if(*opt.ids&&!scat(opt.ids,sizeof(opt.ids),",")) return 0; if(!scat(opt.ids,sizeof(opt.ids),n)) return 0;
 }
 return *opt.ids!=0;
}
static void details(void) {
 int index=(int)SendMessageA(listbox,LB_GETCARETINDEX,0,0); Device *d; char msg[4096];
 if(index<0||(U32)index>=visible_count) return; d=visible[index];
 scopy(msg,sizeof(msg),d->description); scat(msg,sizeof(msg),"\r\n\r\nClass: "); scat(msg,sizeof(msg),d->class_name); scat(msg,sizeof(msg),"\r\nKey: "); scat(msg,sizeof(msg),d->key);
 scat(msg,sizeof(msg),"\r\nReported provider (signature unchecked): "); scat(msg,sizeof(msg),d->provider); scat(msg,sizeof(msg),"\r\nDate / version: "); scat(msg,sizeof(msg),d->date); scat(msg,sizeof(msg)," / "); scat(msg,sizeof(msg),d->version);
 scat(msg,sizeof(msg),"\r\nINF: "); scat(msg,sizeof(msg),d->infname); scat(msg,sizeof(msg),"\r\nSection: "); scat(msg,sizeof(msg),d->section); scat(msg,sizeof(msg),"\r\nHardware ID:\r\n"); scat(msg,sizeof(msg),d->hardware);
 scat(msg,sizeof(msg),"\r\n\r\nThe registry may include disconnected devices."); MessageBoxA(window,msg,"Driver details",MB_OK|MB_ICONINFORMATION);
}
static HWND settings,offedit,regedit,origedit,osbox,mediaedit,orphcheck,mscheck,partialcheck,snapcheck;
static int settings_done;
static LRESULT WIN settings_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
 switch(msg) {
  case WM_CREATE: {
   int i; char media[2200]; settings=w;
   ctl(w,"STATIC","Offline Windows folder (leave blank for this computer):",0,10,10,490,18,0); offedit=ctl(w,"EDIT",opt.offline,WS_TABSTOP|ES_AUTOHSCROLL,10,30,398,22,201); ctl(w,"BUTTON","Browse",WS_TABSTOP,416,30,74,22,211);
   ctl(w,"STATIC","Offline registry (defaults to SYSTEM.DAT in the Windows folder):",0,10,60,490,18,0); regedit=ctl(w,"EDIT",opt.registry,WS_TABSTOP|ES_AUTOHSCROLL,10,80,480,22,202);
   ctl(w,"STATIC","Original Windows path (if missing from the registry):",0,10,110,490,18,0); origedit=ctl(w,"EDIT",opt.original,WS_TABSTOP|ES_AUTOHSCROLL,10,130,300,22,203);
   ctl(w,"STATIC","Offline OS:",0,320,112,160,18,0); osbox=ctl(w,"COMBOBOX","",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,320,130,170,130,204);
   SendMessageA(osbox,CB_ADDSTRING,0,(LPARAM)"Detect automatically"); SendMessageA(osbox,CB_ADDSTRING,0,(LPARAM)"Windows 95"); SendMessageA(osbox,CB_ADDSTRING,0,(LPARAM)"Windows 98/98 SE"); SendMessageA(osbox,CB_ADDSTRING,0,(LPARAM)"Windows Me"); SendMessageA(osbox,CB_SETCURSEL,opt.offline_minor==0?1:opt.offline_minor==10?2:opt.offline_minor==90?3:0,0);
   ctl(w,"STATIC","Original media or CD folders (up to 8, separated by semicolons):",0,10,162,480,18,0); media[0]=0; for(i=0;i<opt.media_count;++i) { if(i) scat(media,sizeof(media),";"); scat(media,sizeof(media),opt.media[i]); }
   mediaedit=ctl(w,"EDIT",media,WS_TABSTOP|ES_AUTOHSCROLL,10,184,398,22,205); SendMessageA(mediaedit,EM_LIMITTEXT,2100,0); ctl(w,"BUTTON","Browse",WS_TABSTOP,416,184,74,22,212);
   ctl(w,"STATIC","Single-volume CABs: stored and MSZIP compression.",0,10,212,480,26,0);
   orphcheck=ctl(w,"BUTTON","Include class entries without an Enum association",WS_TABSTOP|BS_AUTOCHECKBOX,10,244,480,22,206); SendMessageA(orphcheck,BM_SETCHECK,opt.orphans,0);
   mscheck=ctl(w,"BUTTON","Exclude entries whose reported provider contains Microsoft",WS_TABSTOP|BS_AUTOCHECKBOX,10,272,480,22,207); SendMessageA(mscheck,BM_SETCHECK,opt.exclude_microsoft,0);
   partialcheck=ctl(w,"BUTTON","Allow preparation from a manually reviewed partial backup",WS_TABSTOP|BS_AUTOCHECKBOX,10,300,480,22,208); SendMessageA(partialcheck,BM_SETCHECK,opt.allow_partial,0);
   snapcheck=ctl(w,"BUTTON","Archive VMM32.VXD and IOSUBSYS drivers separately",WS_TABSTOP|BS_AUTOCHECKBOX,10,326,480,22,213);
   SendMessageA(snapcheck,BM_SETCHECK,opt.snapshot,0); EnableWindow(snapcheck,mode()==OP_BACKUP);
   ctl(w,"BUTTON","Apply",WS_TABSTOP|BS_DEFPUSHBUTTON,300,357,90,25,209); ctl(w,"BUTTON","Cancel",WS_TABSTOP,400,357,90,25,210);
   SendMessageA(offedit,EM_LIMITTEXT,259,0); SendMessageA(regedit,EM_LIMITTEXT,259,0); SendMessageA(origedit,EM_LIMITTEXT,259,0); return 0;
  }
  case WM_COMMAND:
   if(LOWORD(wp)==211) { browse_to(w,offedit); return 0; }
   if(LOWORD(wp)==212) { browse_to(w,mediaedit); return 0; }
   if(LOWORD(wp)==209) {
    Options next=opt; char media[2200],*p; int os;
    GetWindowTextA(offedit,next.offline,sizeof(next.offline)); GetWindowTextA(regedit,next.registry,sizeof(next.registry)); GetWindowTextA(origedit,next.original,sizeof(next.original)); GetWindowTextA(mediaedit,media,sizeof(media));
    next.media_count=0; p=media;
    while(*p) { char *b=p,*v; while(*p&&*p!=';') ++p; if(*p) *p++=0; v=trim(b); if(!*v) continue;
     if(next.media_count>=MAX_MEDIA||!scopy(next.media[next.media_count++],260,v)) { MessageBoxA(w,"Enter up to 8 paths of at most 259 characters each.","Invalid media paths",MB_OK|MB_ICONWARNING); return 0; }
    }
    os=(int)SendMessageA(osbox,CB_GETCURSEL,0,0); next.offline_minor=os==1?0:os==2?10:os==3?90:-1;
    next.snapshot=SendMessageA(snapcheck,BM_GETCHECK,0,0)==1;
    next.orphans=SendMessageA(orphcheck,BM_GETCHECK,0,0)==1; next.exclude_microsoft=SendMessageA(mscheck,BM_GETCHECK,0,0)==1; next.allow_partial=SendMessageA(partialcheck,BM_GETCHECK,0,0)==1;
    opt=next; clear_preview(); DestroyWindow(w); return 0;
   }
   if(LOWORD(wp)==210) { DestroyWindow(w); return 0; } break;
  case WM_CLOSE: DestroyWindow(w); return 0;
  case WM_DESTROY: settings_done=1; settings=0; return 0;
 }
 return DefWindowProcA(w,msg,wp,lp);
}
static void show_settings(void) {
 RECT r; MSG message; int n; DWORD style=WS_CAPTION|WS_SYSMENU;
 r.left=r.top=0; r.right=500; r.bottom=393; AdjustWindowRect(&r,style,0); settings_done=0;
 settings=CreateWindowExA(WS_EX_CONTROLPARENT,"9xdriversbkpSettings","Sources and options",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,window,0,instance,0);
 if(!settings) return; EnableWindow(window,0); ShowWindow(settings,SW_SHOWNORMAL);
 while(!settings_done&&(n=GetMessageA(&message,0,0,0))>0) if(!IsDialogMessageA(settings,&message)) { TranslateMessage(&message); DispatchMessageA(&message); }
 EnableWindow(window,1); ui_busy(0);
}
static void reset_job(int preserve) {
 Device *devices=preserve?g.devices:0,*last=preserve?g.last:0; U32 count=preserve?g.devicecount:0,warnings=preserve?g.warnings:0; char hostwin[260],hostsys[260]; int host=g.host_compatible;
 scopy(hostwin,sizeof(hostwin),g.host_windows); scopy(hostsys,sizeof(hostsys),g.host_system);
 if(!preserve) release_devices(); offline_close(); release_files(); media_close(); mem_free(g.buffer);
 memset(&g,0,sizeof(g)); g.window=window; g.devices=devices; g.last=last; g.devicecount=count; g.warnings=warnings; g.host_compatible=host; g.os_minor=hostminor;
 scopy(g.host_windows,sizeof(g.host_windows),hostwin); scopy(g.host_system,sizeof(g.host_system),hostsys); scopy(g.windows,sizeof(g.windows),hostwin); scopy(g.system,sizeof(g.system),hostsys);
}
static int prepare_preview(void) {
 BackupManifest *m; ManifestPackage *p; char dir[260];
 if(!validate_input_dir(opt.input,dir)) return EXIT_USAGE; m=read_portable_manifest(dir); if(!m) return EXIT_ERROR;
 for(p=m->pkgs;p;p=p->next) {
  Device *d=mem_alloc(sizeof(*d)); const char *s=p->id+1; if(!d) break;
  while(*s) d->id=d->id*10+(unsigned)(*s++-'0'); ++g.devicecount;
  scopy(d->key,sizeof(d->key),p->key); scopy(d->class_name,sizeof(d->class_name),p->class_name); scopy(d->description,sizeof(d->description),p->description); scopy(d->provider,sizeof(d->provider),p->provider); scopy(d->date,sizeof(d->date),p->date); scopy(d->version,sizeof(d->version),p->version); scopy(d->infname,sizeof(d->infname),p->inf); scopy(d->section,sizeof(d->section),p->section); scopy(d->hardware,sizeof(d->hardware),p->hardware); scopy(d->state,sizeof(d->state),p->state);
  if(g.last) g.last->next=d; else g.devices=d; g.last=d;
 }
 free_portable_manifest(m); apply_filters(); return g.fatal?EXIT_ERROR:EXIT_OK;
}
static DWORD WIN job_worker(void *unused) { (void)unused; if(preview_job&&preview_mode==OP_PREPARE) g.exit_code=prepare_preview(); else g.exit_code=execute_operation(); PostMessageA(window,MSG_DONE,0,0); return (DWORD)g.exit_code; }
static void start_job(int preview) {
 HANDLE thread; DWORD tid; int operation=mode(),preserve;
 if(busy) return; opt.operation=operation; opt.cli=0; opt.log[0]=0; opt.ids[0]=0; opt.input[0]=0; opt.other[0]=0; opt.out[0]=0;
 GetWindowTextA(aclass,opt.class_filter,sizeof(opt.class_filter)); GetWindowTextA(aprovider,opt.provider_filter,sizeof(opt.provider_filter));
 if(operation==OP_VERIFY||operation==OP_COMPARE||operation==OP_PREPARE) GetWindowTextA(inputa,opt.input,sizeof(opt.input));
 if(operation==OP_COMPARE) GetWindowTextA(inputb,opt.other,sizeof(opt.other)); if(operation!=OP_VERIFY) GetWindowTextA(output,opt.out,sizeof(opt.out));
 if(!preview&&((operation!=OP_VERIFY&&!*opt.out)||((operation==OP_VERIFY||operation==OP_COMPARE||operation==OP_PREPARE)&&!*opt.input)||(operation==OP_COMPARE&&!*opt.other))) { MessageBoxA(window,"Enter the paths required for the selected operation.","Missing paths",MB_OK|MB_ICONWARNING); return; }
 preserve=!preview&&g.devices&&(operation==OP_BACKUP||operation==OP_LIST||operation==OP_PREPARE);
 if(preserve&&!collect_selection()) { MessageBoxA(window,"Select at least one entry matching the current filters.","Empty or oversized selection",MB_OK|MB_ICONWARNING); return; }
 if(operation==OP_PREPARE&&*opt.offline) { MessageBoxA(window,"Clear the offline source in Options before preparing packages.","Options",MB_OK|MB_ICONWARNING); return; }
 reset_job(preserve); preview_job=preview; preview_mode=operation; g.preview=preview;
 if(preview&&operation!=OP_PREPARE) { opt.operation=OP_LIST; opt.out[0]=0; }
 SetWindowTextA(logedit,""); SetWindowTextA(statuslabel,preview?"Loading preview...":"Running. Sources are opened for reading only."); ui_busy(1);
 thread=CreateThread(0,0,job_worker,0,0,&tid);
 if(!thread) { ui_busy(0); SetWindowTextA(statuslabel,"Could not start the worker thread."); } else CloseHandle(thread);
}
static void finished(void) {
 char message[1200],n[16]; const char *text=g.exit_code==EXIT_OK?"Operation completed.":g.exit_code==EXIT_DIFFERENT?"Comparison completed with differences.":g.exit_code==EXIT_PARTIAL?"Partial result or warnings. See the reports.":g.exit_code==EXIT_CANCEL?"Operation cancelled.":g.exit_code==EXIT_USAGE?"Invalid arguments or paths.":g.exit_code==EXIT_PLATFORM?"Live backup requires Windows 95/98/Me.":"Operation or integrity check failed.";
 ui_busy(0);
 if(preview_job&&(g.exit_code==EXIT_OK||g.exit_code==EXIT_PARTIAL)) { populate(); g.preview=0; return; }
 clear_preview(); g.preview=0; SetWindowTextA(statuslabel,text); scopy(message,sizeof(message),text); number((U32)g.exit_code,n); scat(message,sizeof(message),"\r\nCode: "); scat(message,sizeof(message),n);
 if(*g.run) { scat(message,sizeof(message),"\r\n\r\nFolder:\r\n"); scat(message,sizeof(message),g.run); }
 scat(message,sizeof(message),"\r\n\r\nSee the log and reports. No drivers were installed.\r\nFile integrity does not establish that a driver can be reinstalled.");
 MessageBoxA(window,message,"Result - 9xdriversbkp",MB_OK|(g.exit_code>=EXIT_ERROR?MB_ICONWARNING:MB_ICONINFORMATION));
}
static LRESULT WIN window_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
 switch(msg) {
  case WM_CREATE: {
   char initial[260]; window=w; font=GetStockObject(DEFAULT_GUI_FONT);
   ctl(w,"STATIC","Operation:",0,10,11,90,20,0); modebox=ctl(w,"COMBOBOX","",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,110,8,325,150,ID_MODE);
   SendMessageA(modebox,CB_ADDSTRING,0,(LPARAM)"Back up drivers from this PC or an offline source"); SendMessageA(modebox,CB_ADDSTRING,0,(LPARAM)"Verify backup integrity"); SendMessageA(modebox,CB_ADDSTRING,0,(LPARAM)"Compare two backups"); SendMessageA(modebox,CB_ADDSTRING,0,(LPARAM)"Prepare packages for manual restore"); SendMessageA(modebox,CB_ADDSTRING,0,(LPARAM)"Export driver inventory"); SendMessageA(modebox,CB_SETCURSEL,0,0);
   advanced=ctl(w,"BUTTON","Sources / Options",WS_TABSTOP,445,8,165,24,ID_ADVANCED);
   ctl(w,"STATIC","Backup A:",0,10,46,95,20,0); inputa=ctl(w,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,110,42,405,24,ID_INPUTA); browsea=ctl(w,"BUTTON","Browse...",WS_TABSTOP,525,42,85,24,ID_BROWSEA);
   ctl(w,"STATIC","Backup B:",0,10,76,95,20,0); inputb=ctl(w,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,110,72,405,24,0); browseb=ctl(w,"BUTTON","Browse...",WS_TABSTOP,525,72,85,24,ID_BROWSEB);
   ctl(w,"STATIC","Destination:",0,10,106,95,20,0); scopy(initial,sizeof(initial),g.windows); initial[3]=0; scat(initial,sizeof(initial),"DRVBAK"); output=ctl(w,"EDIT",initial,WS_TABSTOP|ES_AUTOHSCROLL,110,102,405,24,0); browseout=ctl(w,"BUTTON","Browse...",WS_TABSTOP,525,102,85,24,ID_BROWSEOUT);
   SendMessageA(inputa,EM_LIMITTEXT,220,0); SendMessageA(inputb,EM_LIMITTEXT,220,0); SendMessageA(output,EM_LIMITTEXT,140,0);
   ctl(w,"STATIC","Class:",0,10,142,50,20,0); aclass=ctl(w,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,60,138,140,23,0);
   ctl(w,"STATIC","Provider:",0,212,142,66,20,0); aprovider=ctl(w,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,280,138,225,23,0); apply=ctl(w,"BUTTON","Apply filters",WS_TABSTOP,515,138,95,23,ID_APPLY);
   SendMessageA(aclass,EM_LIMITTEXT,127,0); SendMessageA(aprovider,EM_LIMITTEXT,255,0);
   listbox=ctl(w,"LISTBOX","",WS_TABSTOP|WS_VSCROLL|WS_HSCROLL|LBS_NOTIFY|LBS_EXTENDEDSEL|LBS_NOINTEGRALHEIGHT,10,170,600,100,ID_LIST);
   scan=ctl(w,"BUTTON","Scan / Preview",WS_TABSTOP,10,278,145,24,ID_SCAN); allbutton=ctl(w,"BUTTON","All",WS_TABSTOP,165,278,70,24,ID_ALL); nonebutton=ctl(w,"BUTTON","None",WS_TABSTOP,245,278,80,24,ID_NONE); detailbutton=ctl(w,"BUTTON","Details",WS_TABSTOP,335,278,85,24,ID_DETAILS);
   ctl(w,"STATIC","ID / Class / Description / Provider / Version",0,10,311,390,18,0);
   go=ctl(w,"BUTTON","Run",WS_TABSTOP|BS_DEFPUSHBUTTON,10,335,130,27,ID_GO); stop=ctl(w,"BUTTON","Cancel",WS_TABSTOP,150,335,105,27,ID_STOP); ctl(w,"BUTTON","Help",WS_TABSTOP,450,335,70,27,ID_HELP); ctl(w,"BUTTON","Close",WS_TABSTOP,530,335,80,27,ID_EXIT);
   logedit=ctl(w,"EDIT","",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL,10,371,600,42,0); SendMessageA(logedit,EM_LIMITTEXT,30000,0);
   statuslabel=ctl(w,"STATIC","Ready. Select an operation above.",0,10,421,600,20,0); ui_busy(0); return 0;
  }
  case WM_COMMAND:
   switch(LOWORD(wp)) {
    case ID_GO: start_job(0); break;
    case ID_SCAN: start_job(1); break;
    case ID_STOP: if(busy) { InterlockedExchange(&g.cancel,1); EnableWindow(stop,0); SetWindowTextA(statuslabel,"Cancellation requested. Saving partial results..."); } break;
    case ID_INPUTA: if(HIWORD(wp)==0x300&&!busy&&listbox) clear_preview(); break;
    case ID_MODE: if(HIWORD(wp)==1&&!busy) { clear_preview(); ui_busy(0); } break;
    case ID_ADVANCED: if(!busy) show_settings(); break;
    case ID_APPLY: if(!busy) filter(); break;
    case ID_ALL: if(!busy) SendMessageA(listbox,LB_SETSEL,1,-1); break;
    case ID_NONE: if(!busy) SendMessageA(listbox,LB_SETSEL,0,-1); break;
    case ID_DETAILS: if(!busy) details(); break;
    case ID_LIST: if(HIWORD(wp)==2&&!busy) details(); break;
    case ID_BROWSEA: if(!busy) { browse_to(w,inputa); clear_preview(); } break;
    case ID_BROWSEB: if(!busy) browse_to(w,inputb); break;
    case ID_BROWSEOUT: if(!busy) browse_to(w,output); break;
    case ID_HELP: MessageBoxA(w,cli_help(),"Help - 9xdriversbkp",MB_OK|MB_ICONINFORMATION); break;
    case ID_EXIT: PostMessageA(w,WM_CLOSE,0,0); break;
   } return 0;
  case MSG_LOG: { char *s=(char *)lp; int n=GetWindowTextLengthA(logedit); if(n>26000) { SetWindowTextA(logedit,"[Earlier messages are available in the reports]\r\n"); n=GetWindowTextLengthA(logedit); } SendMessageA(logedit,EM_SETSEL,(WPARAM)n,n); SendMessageA(logedit,EM_REPLACESEL,0,(LPARAM)s); SendMessageA(logedit,EM_REPLACESEL,0,(LPARAM)"\r\n"); mem_free(s); return 0; }
  case MSG_DONE: finished(); return 0;
  case WM_CLOSE:
   if(busy) { if(MessageBoxA(w,"Cancel this operation? You can close the window once the files\r\nare closed and partial results are saved.","9xdriversbkp",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES) { InterlockedExchange(&g.cancel,1); EnableWindow(stop,0); } return 0; }
   DestroyWindow(w); return 0;
  case WM_DESTROY: clear_preview(); PostQuitMessage(g.exit_code); return 0;
 }
 return DefWindowProcA(w,msg,wp,lp);
}
void start(void) {
 WNDCLASSA wc; MSG msg; OSVERSIONINFOA os; RECT rect; DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX; int r; char error[256];
 SetErrorMode(0x8001); g_heap=GetProcessHeap(); instance=GetModuleHandleA(0);
 memset(&os,0,sizeof(os)); os.dwOSVersionInfoSize=sizeof(os);
 g.host_compatible=GetVersionExA(&os)&&os.dwPlatformId==1&&os.dwMajorVersion==4&&(os.dwMinorVersion==0||os.dwMinorVersion==10||os.dwMinorVersion==90); g.os_minor=hostminor=os.dwMinorVersion;
 if(!GetWindowsDirectoryA(g.windows,sizeof(g.windows))||!GetSystemDirectoryA(g.system,sizeof(g.system))) ExitProcess(EXIT_ERROR);
 scopy(g.host_windows,sizeof(g.host_windows),g.windows); scopy(g.host_system,sizeof(g.host_system),g.system);
 if(!parse_options(GetCommandLineA(),&opt,error,sizeof(error))) ExitProcess(EXIT_USAGE);
 if(opt.cli) { int code=execute_operation(); finish_resources(); ExitProcess((UINT)code); }
 comready=CoInitialize(0)>=0;
 memset(&wc,0,sizeof(wc)); wc.lpfnWndProc=window_proc; wc.hInstance=instance; wc.hCursor=LoadCursorA(0,IDC_ARROW); wc.hIcon=LoadIconA(instance,(const char *)101); wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1); wc.lpszClassName="9xdriversbkpWindow";
 if(!RegisterClassA(&wc)) ExitProcess(EXIT_ERROR); wc.lpfnWndProc=settings_proc; wc.lpszClassName="9xdriversbkpSettings"; if(!RegisterClassA(&wc)) ExitProcess(EXIT_ERROR);
 rect.left=rect.top=0; rect.right=620; rect.bottom=446; AdjustWindowRect(&rect,style,0);
 window=CreateWindowExA(WS_EX_CONTROLPARENT,"9xdriversbkpWindow","9xdriversbkp " APP_VERSION " - Driver backup",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,0,0,instance,0);
 if(!window) ExitProcess(EXIT_ERROR); g.window=window; ShowWindow(window,SW_SHOWNORMAL); UpdateWindow(window);
 while((r=GetMessageA(&msg,0,0,0))>0) if(!IsDialogMessageA(window,&msg)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
 if(comready) CoUninitialize(); ExitProcess(r<0?EXIT_ERROR:(UINT)msg.wParam);
}
