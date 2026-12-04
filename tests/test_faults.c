#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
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
int main(void) {
 char temporary[]="/tmp/drvsave-faults-XXXXXX",path[260],sha[65],oldsha[65]; char *s; U32 size,crc;
 CHECK(mkdtemp(temporary)!=0); mock_init(temporary); reset(); source();
 mock_put("C:\\OUTPUT\\BAK0001\\KEEP.TXT","EXISTING BACKUP"); command("C:\\OUTPUT"); CHECK(execute_operation()==EXIT_OK); CHECK(!strcmp(g.result,"C:\\OUTPUT\\BAK0002")); CHECK(verify_backup(g.result)==EXIT_OK); CHECK(is_file("C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\extra.inf")); CHECK(sha_file("C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\payload.vxd",&size,oldsha));
 s=mock_read("C:\\OUTPUT\\BAK0001\\KEEP.TXT"); CHECK(s&&!strcmp(s,"EXISTING BACKUP")); free(s);
 reset(); command("C:\\OUTPUT"); mock_fail_write_to("FILES.CSV"); CHECK(execute_operation()==EXIT_ERROR); CHECK(g.fatal&&g.device_done==0); mock_fail_write_to(""); CHECK(is_file("C:\\OUTPUT\\ERR0003\\STATO.TXT")); CHECK(verify_backup(g.run)==EXIT_PARTIAL);
 reset(); command("C:\\OUTPUT"); mock_fail_flush_to("MANIFEST.DSV"); CHECK(execute_operation()==EXIT_ERROR); CHECK(is_file("C:\\OUTPUT\\WRK0004\\IN_CORSO.TXT")); CHECK(!is_file("C:\\OUTPUT\\WRK0004\\MANIFEST.DSV")); mock_fail_flush_to("");
 reset(); command("C:\\OUTPUT"); mock_fail_move(1); CHECK(execute_operation()==EXIT_ERROR); CHECK(is_file("C:\\OUTPUT\\WRK0005\\IN_CORSO.TXT")); CHECK(is_file("C:\\OUTPUT\\WRK0005\\MANIFEST.DSV")); CHECK(!*g.result); CHECK(verify_backup(g.run)==EXIT_PARTIAL); mock_fail_move(0);
 reset(); command("C:\\OUTPUT"); mock_cancel_on_write("payload.vxd"); CHECK(execute_operation()==EXIT_CANCEL); CHECK(!strcmp(g.result,"C:\\OUTPUT\\INT0006")); CHECK(!is_file("C:\\OUTPUT\\INT0006\\D1\\PACKAGE\\payload.vxd")); g.cancel=0; CHECK(verify_backup(g.result)==EXIT_PARTIAL);
 reset(); g.buffer=mem_alloc(16384); CHECK(g.buffer!=0); mock_mutate_on_write("changed.vxd","C:\\WINDOWS\\SYSTEM\\payload.vxd","PAYLOAD MODIFIED"); CHECK(!copy_verified("C:\\WINDOWS\\SYSTEM\\payload.vxd","C:\\COPY\\changed.vxd",&size,&crc)); CHECK(!is_file("C:\\COPY\\changed.vxd")); mock_put("C:\\WINDOWS\\SYSTEM\\payload.vxd","PAYLOAD ORIGINAL");
 reset(); g.host_compatible=0; opt.operation=OP_PREPARE; strcpy(opt.input,"C:\\OUTPUT\\BAK0002"); strcpy(opt.out,"C:\\PREPARE"); mock_mutate_on_write("payload.vxd","C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\payload.vxd","RACE CHANGED"); CHECK(execute_operation()==EXIT_PARTIAL); CHECK(is_file("C:\\PREPARE\\PRE0001\\PREPARAZIONE_FILE.CSV")); CHECK(is_file("C:\\PREPARE\\PRE0001\\DIAGNOSTICA_SORGENTE\\FILES.CSV")); CHECK(!is_file("C:\\PREPARE\\PRE0001\\D1\\PACKAGE\\payload.vxd")); CHECK(verify_backup(g.result)==EXIT_PARTIAL);
 s=mock_read("C:\\PREPARE\\PRE0001\\PREPARAZIONE_FILE.CSV"); CHECK(s&&strstr(s,"FALLITO")&&strstr(s,"payload.vxd")); free(s); mock_put("C:\\OUTPUT\\BAK0002\\D1\\PACKAGE\\payload.vxd","PAYLOAD ORIGINAL");
 reset(); CHECK(verify_backup("C:\\OUTPUT\\BAK0002")==EXIT_OK); opt.operation=OP_PREPARE; strcpy(opt.input,"C:\\OUTPUT\\BAK0002"); strcpy(opt.out,"C:\\PREPARE"); CHECK(execute_operation()==EXIT_OK); s=mock_read("C:\\PREPARE\\PRE0002\\RIPRISTINO.CSV"); CHECK(s&&strstr(s,"HARDWARE_ID_CORRISPONDENTE_NON_COLLAUDATO")); free(s); CHECK(verify_backup(g.result)==EXIT_OK);
 reset(); CHECK(MoveFileA("C:\\OUTPUT\\BAK0002","C:\\Protected backup")); mock_alias("C:\\PROTEC~1","C:\\Protected backup"); CHECK(protected_path("C:\\PROTEC~1\\SUB","C:\\Protected backup")); CHECK(!protected_path("C:\\OTHER\\SUB","C:\\Protected backup"));
 opt.operation=OP_PREPARE; strcpy(opt.input,"C:\\Protected backup"); strcpy(opt.out,"C:\\PROTEC~1\\SUB"); CHECK(execute_operation()==EXIT_USAGE); CHECK(GetFileAttributesA("C:\\Protected backup\\SUB")==INVALID_FILE_ATTRIBUTES);
 opt.operation=OP_VERIFY; opt.out[0]=0; strcpy(opt.log,"C:\\PROTEC~1\\new.txt"); CHECK(execute_operation()==EXIT_USAGE); CHECK(!is_file("C:\\Protected backup\\new.txt"));
 opt.log[0]=0; CHECK(execute_operation()==EXIT_OK); CHECK(sha_file("C:\\Protected backup\\D1\\PACKAGE\\payload.vxd",&size,sha)&&!strcmp(sha,oldsha)); mock_alias("","");
 /* Selection applies to driver groups and never rewrites the selected source. */
 reset(); source(); opt.operation=OP_LIST; strcpy(opt.out,"C:\\INVENTORY"); strcpy(opt.provider_filter,"vendor"); CHECK(execute_operation()==EXIT_OK); CHECK(path_join(path,g.result,"DRIVERS.CSV")); s=mock_read(path); CHECK(s&&strstr(s,"Fixture vendor")&&strstr(s,"1.0.0")); free(s);
 reset(); source(); command("C:\\FILTERED"); strcpy(opt.provider_filter,"NO SUCH VENDOR"); CHECK(execute_operation()==EXIT_ERROR); CHECK(!is_file("C:\\FILTERED\\BAK0001\\MANIFEST.DSV"));
 finish_resources(); printf("PASS: %u fault-injection/8.3-alias/CopyINF/source-race/filter assertions.\n",tests); printf("Fixture output: %s\n",temporary); return 0;
}
