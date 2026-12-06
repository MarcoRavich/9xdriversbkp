#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "mock_win32.h"
static unsigned tests;
#define CHECK(x) do { ++tests; if(!(x)) { fprintf(stderr,"FAIL faults line %d: %s\n",__LINE__,#x); exit(1); } }while(0)
static void reset(void) {
 finish_resources(); memset(&g,0,sizeof(g)); memset(&opt,0,sizeof(opt)); opt.orphans=1; opt.offline_minor=-1;
 g_heap=GetProcessHeap(); strcpy(g.windows,"C:\\WINDOWS"); strcpy(g.system,"C:\\WINDOWS\\SYSTEM"); strcpy(g.host_windows,g.windows); strcpy(g.host_system,g.system); g.os_minor=10; g.host_compatible=1;
 mock_fail_write_to(""); mock_fail_flush_to(""); mock_fail_move(0); mock_cancel_on_write(""); mock_alias("","");
}
static void source(void) {
 mock_clear_registry(); mock_put("C:\\WINDOWS\\INF\\test.inf","[Version]\nSignature=\"$CHICAGO$\"\nProvider=Fixture vendor\nDriverVer=01/01/2000,1.0.0\n[Install]\nCopyFiles=@payload.vxd\nCopyINF=extra.inf\n[DestinationDirs]\nDefaultDestDir=11\n[SourceDisksFiles]\npayload.vxd=1\n[SourceDisksNames]\n1=\"Disk\"\n");
 mock_put("C:\\WINDOWS\\INF\\extra.inf","[Version]\nSignature=\"$CHICAGO$\"\n"); mock_put("C:\\WINDOWS\\SYSTEM\\payload.vxd","PAYLOAD ORIGINAL");
 mock_value("Enum\\PCI\\DEV1\\0000","Driver","Media\\0000"); mock_value("Enum\\PCI\\DEV1\\0000","HardwareID","PCI\\SYNTHETIC"); mock_value(CLASS_ROOT "\\Media\\0000","InfPath","test.inf"); mock_value(CLASS_ROOT "\\Media\\0000","InfSection","Install");
}
static void command(const char *dest) { opt.operation=OP_BACKUP; strcpy(opt.out,dest); }
static void snapshot_tests(const char *root) {
 const char *vmm="C:\\WINDOWS\\SYSTEM\\VMM32.VXD";
 const char *saved="C:\\ARCHIVE\\BAK0002\\SNAPSHOT\\SYSTEM\\VMM32.VXD";
 const char *ios="C:\\ARCHIVE\\BAK0002\\SNAPSHOT\\SYSTEM\\IOSUBSYS";
 Options parsed;
 char error[256],host[1024],path[260];
 char *data;
 CHECK(parse_options("9xdriversbkp /backup /out C:\\OUT /snapshot",&parsed,error,sizeof(error)) && parsed.snapshot);
 CHECK(!parse_options("9xdriversbkp /list /out C:\\OUT /snapshot",&parsed,error,sizeof(error)));
 CHECK(!parse_options("9xdriversbkp /verify /input C:\\OUT /snapshot",&parsed,error,sizeof(error)));
 CHECK(!parse_options("9xdriversbkp /backup /out C:\\OUT /snapshot /snapshot",&parsed,error,sizeof(error)));
 reset(); source();
 mock_put("\\\\server\\share\\dir\\file","UNC");
 CHECK(path_without_reparse("\\\\server\\share\\dir\\file",0));
 CHECK(path_without_reparse("\\\\server\\share\\dir\\new",1));
 CHECK(!path_without_reparse("\\\\server\\share\\missing",0));
 mock_put(vmm,"IMAGE");
 mock_put("C:\\WINDOWS\\SYSTEM\\IOSUBSYS\\fixture.pDr","PDR");
 mock_put("C:\\WINDOWS\\SYSTEM\\IOSUBSYS\\fixture.mpd","MPD");
 mock_put("C:\\WINDOWS\\SYSTEM\\IOSUBSYS\\fixture.vxd","VXD");
 mock_put("C:\\WINDOWS\\SYSTEM\\IOSUBSYS\\notes.txt","OUT OF SCOPE");
 mock_put("C:\\WINDOWS\\SYSTEM\\IOSUBSYS\\sub\\nested.pdr","OUT OF SCOPE");
 command("C:\\ARCHIVE"); CHECK(execute_operation()==EXIT_OK);
 CHECK(!is_dir("C:\\ARCHIVE\\BAK0001\\SNAPSHOT"));
 reset(); command("C:\\ARCHIVE"); opt.snapshot=1;
 CHECK(execute_operation()==EXIT_OK && g.snapshot_copied==4 && !g.snapshot_failed);
 data=mock_read(saved); CHECK(data && !strcmp(data,"IMAGE")); free(data);
 CHECK(path_join(path,ios,"fixture.pDr") && is_file(path));
 CHECK(path_join(path,ios,"fixture.vxd") && is_file(path));
 CHECK(path_join(path,ios,"fixture.mpd") && is_file(path));
 CHECK(path_join(path,ios,"notes.txt") && !is_file(path));
 CHECK(path_join(path,ios,"sub") && !is_dir(path));
 CHECK(!is_file("C:\\ARCHIVE\\BAK0002\\D1\\PACKAGE\\VMM32.VXD"));
 CHECK(verify_backup(g.result)==EXIT_OK);
 data=mock_read("C:\\ARCHIVE\\BAK0002\\FILES.CSV");
 CHECK(data && strstr(data,"ARCHIVED_VERIFIED") && strstr(data,"fixture.pDr")); free(data);
 mock_put(saved,"OTHER"); CHECK(verify_backup(g.result)==EXIT_ERROR);
 mock_put(saved,"IMAGE"); CHECK(DeleteFileA(saved)); CHECK(verify_backup(g.result)==EXIT_ERROR);
 mock_put(saved,"IMAGE");
 CHECK(MoveFileA("C:\\ARCHIVE\\BAK0002","C:\\ARCHIVE\\MOVED"));
 reset(); CHECK(verify_backup("C:\\ARCHIVE\\MOVED")==EXIT_OK);
 CHECK(prepare_restore("C:\\ARCHIVE\\MOVED","C:\\STAGING")==EXIT_OK);
 CHECK(!is_dir("C:\\STAGING\\PRE0001\\SNAPSHOT") && !is_file("C:\\STAGING\\PRE0001\\D1\\PACKAGE\\VMM32.VXD"));
 reset(); command("C:\\ARCHIVE"); opt.snapshot=1;
 mock_cancel_on_write("SNAPSHOT\\SYSTEM\\VMM32.VXD");
 CHECK(execute_operation()==EXIT_CANCEL && !g.snapshot_copied);
 CHECK(!is_file("C:\\ARCHIVE\\INT0002\\SNAPSHOT\\SYSTEM\\VMM32.VXD"));
 g.cancel=0; CHECK(verify_backup(g.result)==EXIT_PARTIAL);
 reset(); command("C:\\ARCHIVE"); opt.snapshot=1;
 mock_mutate_on_write("SNAPSHOT\\SYSTEM\\VMM32.VXD",vmm,"OTHER");
 CHECK(execute_operation()==EXIT_PARTIAL && g.snapshot_failed==1 && g.snapshot_copied==3);
 CHECK(!is_file("C:\\ARCHIVE\\PAR0003\\SNAPSHOT\\SYSTEM\\VMM32.VXD"));
 reset(); command("C:\\ARCHIVE"); opt.snapshot=1; mock_fail_write_to("fixture.mpd");
 CHECK(execute_operation()==EXIT_PARTIAL && g.snapshot_failed==1 && g.snapshot_copied==3);
 CHECK(!is_file("C:\\ARCHIVE\\PAR0004\\SNAPSHOT\\SYSTEM\\IOSUBSYS\\fixture.mpd"));
 CHECK(verify_backup(g.result)==EXIT_PARTIAL);
 snprintf(host,sizeof(host),"%s/C/WINDOWS/SYSTEM/IOSUBSYS/link.pdr",root);
 CHECK(!symlink("../VMM32.VXD",host));
 reset(); command("C:\\ARCHIVE"); opt.snapshot=1;
 CHECK(execute_operation()==EXIT_PARTIAL && g.snapshot_failed==1);
 CHECK(!is_file("C:\\ARCHIVE\\PAR0005\\SNAPSHOT\\SYSTEM\\IOSUBSYS\\link.pdr"));
 CHECK(!unlink(host));
 CHECK(MoveFileA("C:\\WINDOWS\\SYSTEM\\IOSUBSYS","C:\\REMOTE"));
 snprintf(host,sizeof(host),"%s/C/WINDOWS/SYSTEM/IOSUBSYS",root);
 CHECK(!symlink("../../REMOTE",host));
 reset(); command("C:\\ARCHIVE"); opt.snapshot=1;
 CHECK(execute_operation()==EXIT_PARTIAL && g.snapshot_failed==1 && g.snapshot_copied==1);
 CHECK(!is_dir("C:\\ARCHIVE\\PAR0006\\SNAPSHOT\\SYSTEM\\IOSUBSYS"));
 snprintf(host,sizeof(host),"%s/C/REDIRECT",root);
 CHECK(!symlink("WINDOWS",host));
 reset(); command("C:\\REDIRECT\\DEST"); opt.snapshot=1;
 CHECK(execute_operation()==EXIT_USAGE && !is_dir("C:\\WINDOWS\\DEST"));
}
static void extended_snapshot_tests(const char *root) {
 const char *relative[]={"SYSTEM\\VMM32\\override.VxD","SYSTEM\\VMM32\\compat.386",
                         "SYSTEM32\\DRIVERS\\disk.Sys","SYSTEM\\DRIVERS\\bus.sys",
                         "SYSTEM\\IOSUBSYS\\storage.MIN","SYSTEM\\IOSUBSYS\\ios.sys"};
 const char *ini[]={"SYSTEM.INI","WIN.INI","PROTOCOL.INI"};
 char src[260],dst[260],snapshot[260],host[1024],error[256];
 Options parsed;
 unsigned i;
 char *bytes;
 reset(); source();
 /* Start after the original snapshot tests with an ordinary IOSUBSYS. */
 snprintf(host,sizeof(host),"%s/C/WINDOWS/SYSTEM/IOSUBSYS",root);
 CHECK(!unlink(host));
 CHECK(MoveFileA("C:\\REMOTE","C:\\WINDOWS\\SYSTEM\\IOSUBSYS"));
 CHECK(parse_options("9xdriversbkp /backup /out C:\\OUT /snapshot-config",&parsed,error,sizeof(error)) &&
       parsed.snapshot==SNAPSHOT_WITH_INI);
 CHECK(!parse_options("9xdriversbkp /backup /out C:\\OUT /snapshot-config /snapshot",&parsed,error,sizeof(error)));
 CHECK(!parse_options("9xdriversbkp /list /out C:\\OUT /snapshot-config",&parsed,error,sizeof(error)));
 for(i=0;i<sizeof(relative)/sizeof(relative[0]);++i) {
  CHECK(path_join(src,g.windows,relative[i])); mock_put(src,relative[i]);
 }
 for(i=0;i<3;++i) { CHECK(path_join(src,g.windows,ini[i])); mock_put(src,ini[i]); }
 mock_put("C:\\WINDOWS\\SYSTEM32\\DRIVERS\\nested\\ignore.sys","IGNORE");
 mock_put("C:\\WINDOWS\\SYSTEM32\\DRIVERS\\ignore.dll","IGNORE");
 mock_put("C:\\WINDOWS\\SYSTEM\\VMM32\\ignore.sys","IGNORE");
 command("C:\\EXTENDED"); opt.snapshot=SNAPSHOT_DRIVERS;
 CHECK(execute_operation()==EXIT_OK);
 CHECK(path_join(snapshot,g.result,"SNAPSHOT"));
 for(i=0;i<sizeof(relative)/sizeof(relative[0]);++i) {
  CHECK(path_join(dst,snapshot,relative[i])); bytes=mock_read(dst);
  CHECK(bytes && !strcmp(bytes,relative[i])); free(bytes);
 }
 CHECK(path_join(dst,snapshot,"SYSTEM.INI") && !is_file(dst));
 CHECK(path_join(dst,snapshot,"SYSTEM32\\DRIVERS\\nested") && !is_dir(dst));
 CHECK(path_join(dst,snapshot,"SYSTEM32\\DRIVERS\\ignore.dll") && !is_file(dst));
 CHECK(path_join(dst,snapshot,"SYSTEM\\VMM32\\ignore.sys") && !is_file(dst));
 reset(); command("C:\\EXTENDED"); opt.snapshot=SNAPSHOT_WITH_INI;
 CHECK(execute_operation()==EXIT_OK && verify_backup(g.result)==EXIT_OK);
 CHECK(path_join(snapshot,g.result,"SNAPSHOT"));
 for(i=0;i<3;++i) {
  CHECK(path_join(dst,snapshot,ini[i])); bytes=mock_read(dst);
  CHECK(bytes && !strcmp(bytes,ini[i])); free(bytes);
 }
 mock_put(dst,"TAMPER"); CHECK(verify_backup(g.result)==EXIT_ERROR);
 mock_put(dst,ini[2]); CHECK(verify_backup(g.result)==EXIT_OK);
 reset(); CHECK(prepare_restore("C:\\EXTENDED\\BAK0002","C:\\NEWSTAGE")==EXIT_OK);
 CHECK(!is_dir("C:\\NEWSTAGE\\PRE0001\\SNAPSHOT"));
 reset(); command("C:\\EXTENDED"); opt.snapshot=SNAPSHOT_WITH_INI; strcpy(opt.ids,"4096");
 CHECK(execute_operation()==EXIT_PARTIAL && !g.device_done && !g.filecount && g.snapshot_copied>0);
 CHECK(verify_backup(g.result)==EXIT_PARTIAL && !is_dir("C:\\EXTENDED\\PAR0003\\D1"));
 CHECK(DeleteFileA("C:\\WINDOWS\\PROTOCOL.INI"));
 reset(); command("C:\\EXTENDED"); opt.snapshot=SNAPSHOT_WITH_INI;
 CHECK(execute_operation()==EXIT_OK && !g.snapshot_failed);
 snprintf(host,sizeof(host),"%s/C/WINDOWS/PROTOCOL.INI",root);
 CHECK(!symlink("SYSTEM.INI",host));
 reset(); command("C:\\EXTENDED"); opt.snapshot=SNAPSHOT_WITH_INI;
 CHECK(execute_operation()==EXIT_PARTIAL && g.snapshot_failed==1);
 CHECK(!is_file("C:\\EXTENDED\\PAR0005\\SNAPSHOT\\PROTOCOL.INI"));
 CHECK(!unlink(host));
 reset(); command("C:\\EXTENDED"); opt.snapshot=SNAPSHOT_WITH_INI;
 mock_cancel_on_write("SNAPSHOT\\SYSTEM.INI");
 CHECK(execute_operation()==EXIT_CANCEL && !is_file("C:\\EXTENDED\\INT0006\\SNAPSHOT\\SYSTEM.INI"));
 g.cancel=0; CHECK(verify_backup(g.result)==EXIT_PARTIAL);
}

int main(void) {
 char temporary[]="build/9xdriversbkp-faults-XXXXXX",path[260],sha[65],oldsha[65]; char *s; U32 size,crc;
 CHECK(mkdtemp(temporary)!=0); mock_init(temporary); reset(); source();
 mock_put("C:\\OUTPUT\\BAK0001\\KEEP.TXT","EXISTING BACKUP"); command("C:\\OUTPUT"); CHECK(execute_operation()==EXIT_OK); CHECK(!strcmp(g.result,"C:\\OUTPUT\\BAK0002")); CHECK(verify_backup(g.result)==EXIT_OK); CHECK(is_file("C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\extra.inf")); CHECK(sha_file("C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\payload.vxd",&size,oldsha));
 s=mock_read("C:\\OUTPUT\\BAK0001\\KEEP.TXT"); CHECK(s&&!strcmp(s,"EXISTING BACKUP")); free(s);
 reset(); command("C:\\OUTPUT"); mock_fail_write_to("FILES.CSV"); CHECK(execute_operation()==EXIT_ERROR); CHECK(g.fatal&&g.device_done==0); mock_fail_write_to(""); CHECK(is_file("C:\\OUTPUT\\ERR0003\\STATUS.TXT")); CHECK(verify_backup(g.run)==EXIT_PARTIAL);
 reset(); command("C:\\OUTPUT"); mock_fail_flush_to("MANIFEST.DSV"); CHECK(execute_operation()==EXIT_ERROR); CHECK(is_file("C:\\OUTPUT\\WRK0004\\WORKING.TXT")); CHECK(!is_file("C:\\OUTPUT\\WRK0004\\MANIFEST.DSV")); mock_fail_flush_to("");
 reset(); command("C:\\OUTPUT"); mock_fail_move(1); CHECK(execute_operation()==EXIT_ERROR); CHECK(is_file("C:\\OUTPUT\\WRK0005\\WORKING.TXT")); CHECK(is_file("C:\\OUTPUT\\WRK0005\\MANIFEST.DSV")); CHECK(!*g.result); CHECK(verify_backup(g.run)==EXIT_PARTIAL); mock_fail_move(0);
 reset(); command("C:\\OUTPUT"); mock_cancel_on_write("payload.vxd"); CHECK(execute_operation()==EXIT_CANCEL); CHECK(!strcmp(g.result,"C:\\OUTPUT\\INT0006")); CHECK(!is_file("C:\\OUTPUT\\INT0006\\D1\\PACKAGE\\payload.vxd")); g.cancel=0; CHECK(verify_backup(g.result)==EXIT_PARTIAL);
 reset(); mock_mutate_on_write("changed.vxd","C:\\WINDOWS\\SYSTEM\\payload.vxd","PAYLOAD MODIFIED"); CHECK(!copy_verified("C:\\WINDOWS\\SYSTEM\\payload.vxd","C:\\COPY\\changed.vxd",&size,&crc)); CHECK(!is_file("C:\\COPY\\changed.vxd")); mock_put("C:\\WINDOWS\\SYSTEM\\payload.vxd","PAYLOAD ORIGINAL");
 reset(); g.host_compatible=0; opt.operation=OP_PREPARE; strcpy(opt.input,"C:\\OUTPUT\\BAK0002"); strcpy(opt.out,"C:\\PREPARE"); mock_mutate_on_write("payload.vxd","C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\payload.vxd","RACE CHANGED"); CHECK(execute_operation()==EXIT_PARTIAL); CHECK(is_file("C:\\PREPARE\\PRE0001\\PREPFILE.CSV")); CHECK(is_file("C:\\PREPARE\\PRE0001\\SOURCELOG\\FILES.CSV")); CHECK(!is_file("C:\\PREPARE\\PRE0001\\D1\\PACKAGE\\payload.vxd")); CHECK(verify_backup(g.result)==EXIT_PARTIAL);
 s=mock_read("C:\\PREPARE\\PRE0001\\PREPFILE.CSV"); CHECK(s&&strstr(s,"FAILED")&&strstr(s,"payload.vxd")); free(s); mock_put("C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\payload.vxd","PAYLOAD ORIGINAL");
 reset(); CHECK(verify_backup("C:\\OUTPUT\\BAK0002")==EXIT_OK); opt.operation=OP_PREPARE; strcpy(opt.input,"C:\\OUTPUT\\BAK0002"); strcpy(opt.out,"C:\\PREPARE"); CHECK(execute_operation()==EXIT_OK); s=mock_read("C:\\PREPARE\\PRE0002\\RESTORE.CSV"); CHECK(s&&strstr(s,"HARDWARE_ID_MATCH_UNTESTED")); free(s); CHECK(verify_backup(g.result)==EXIT_OK);
 reset(); CHECK(MoveFileA("C:\\OUTPUT\\BAK0002","C:\\Protected backup")); mock_alias("C:\\PROTEC~1","C:\\Protected backup"); CHECK(protected_path("C:\\PROTEC~1\\SUB","C:\\Protected backup")); CHECK(!protected_path("C:\\OTHER\\SUB","C:\\Protected backup"));
 opt.operation=OP_PREPARE; strcpy(opt.input,"C:\\Protected backup"); strcpy(opt.out,"C:\\PROTEC~1\\SUB"); CHECK(execute_operation()==EXIT_USAGE); CHECK(GetFileAttributesA("C:\\Protected backup\\SUB")==INVALID_FILE_ATTRIBUTES);
 opt.operation=OP_VERIFY; opt.out[0]=0; strcpy(opt.log,"C:\\PROTEC~1\\new.txt"); CHECK(execute_operation()==EXIT_USAGE); CHECK(!is_file("C:\\Protected backup\\new.txt"));
 opt.log[0]=0; CHECK(execute_operation()==EXIT_OK); CHECK(sha_file("C:\\Protected backup\\D1\\PACKAGE\\payload.vxd",&size,sha)&&!strcmp(sha,oldsha)); mock_alias("","");
 /* Selection applies to driver groups and never rewrites the selected source. */
 reset(); source(); opt.operation=OP_LIST; strcpy(opt.out,"C:\\INVENTORY"); strcpy(opt.provider_filter,"vendor"); CHECK(execute_operation()==EXIT_OK); CHECK(path_join(path,g.result,"DRIVERS.CSV")); s=mock_read(path); CHECK(s&&strstr(s,"Fixture vendor")&&strstr(s,"1.0.0")); free(s);
 reset(); source(); command("C:\\FILTERED"); strcpy(opt.provider_filter,"NO SUCH VENDOR"); CHECK(execute_operation()==EXIT_ERROR); CHECK(!is_file("C:\\FILTERED\\BAK0001\\MANIFEST.DSV"));
 snapshot_tests(temporary);
 extended_snapshot_tests(temporary);
 finish_resources(); printf("PASS: %u fault-injection/snapshot/alias/source-race/filter assertions.\n",tests); printf("Fixture output: %s\n",temporary); return 0;
}
