#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mock_win32.h"
static unsigned tests;
#define CHECK(x) do { ++tests; if(!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); exit(1); } }while(0)
static void reset(void) { memset(&g,0,sizeof(g)); g_heap=GetProcessHeap(); strcpy(g.windows,"C:\\WINDOWS"); strcpy(g.system,"C:\\WINDOWS\\SYSTEM"); strcpy(g.outbase,"C:\\DRVBAK"); }
static void registry(const char *inf,const char *section) {
 mock_clear_registry(); mock_value("Enum\\ROOT\\DEV\\0000","Driver","Test\\0000");
 mock_value(CLASS_ROOT "\\Test\\0000","InfPath",inf); mock_value(CLASS_ROOT "\\Test\\0000","InfSection",section);
}
int main(void) {
 char temporary[]="/tmp/drvsave-safety-XXXXXX",*s;
 CHECK(mkdtemp(temporary)!=0); mock_init(temporary); reset();
 mock_put("C:\\WINDOWS\\SYSTEM\\payload.vxd","READ ONLY SOURCE");
 mock_put("C:\\WINDOWS\\INF\\evil.inf","[Version]\nSignature=\"$CHICAGO$\"\n[Install]\nCopyFiles=@payload.vxd\n[DestinationDirs]\nDefaultDestDir=11\n[SourceDisksFiles]\npayload.vxd=1,..\\escape\n[SourceDisksNames]\n1=\"Disk\"\n");
 registry("evil.inf","Install"); backup_worker(0);
 CHECK(!g.fatal); CHECK(g.missing==1); CHECK(!is_file("C:\\DRVBAK\\PAR0001\\D1\\escape\\payload.vxd"));
 CHECK(!is_file("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\payload.vxd"));
 s=mock_read("C:\\WINDOWS\\SYSTEM\\payload.vxd"); CHECK(s&&!strcmp(s,"READ ONLY SOURCE")); free(s);
 /* Invalid INF files are still preserved; the parser error is explicit. */
 reset(); registry("broken.inf","Install"); mock_put("C:\\WINDOWS\\INF\\broken.inf","[broken\ninvalid\n"); backup_worker(0);
 CHECK(!g.fatal); CHECK(g.missing==1); CHECK(is_file("C:\\DRVBAK\\PAR0002\\D1\\PACKAGE\\broken.inf"));
 s=mock_read("C:\\DRVBAK\\PAR0002\\LOG.TXT"); CHECK(s&&strstr(s,"INF_NON_ANALIZZABILE")); free(s);
 /* Cyclic Include/Needs and LayoutFile relations terminate and deduplicate. */
 reset(); registry("cycle.inf","Install");
 mock_put("C:\\WINDOWS\\INF\\cycle.inf","[Version]\nLayoutFile=cycle.inf\n[Install]\nInclude=cycle.inf\nNeeds=Install\nCopyFiles=@payload.vxd\n[DestinationDirs]\nDefaultDestDir=11\n[SourceDisksFiles]\npayload.vxd=1\n[SourceDisksNames]\n1=\"Disk\"\n");
 backup_worker(0); CHECK(!g.fatal); CHECK(g.missing==0); CHECK(g.requests==1); CHECK(is_file("C:\\DRVBAK\\BAK0003\\D1\\PACKAGE\\payload.vxd"));
 /* No inferred NT branch when an installation section is unknown. */
 reset(); registry("fallback.inf","");
 mock_put("C:\\WINDOWS\\INF\\fallback.inf","[Version]\n[Legacy]\nCopyFiles=@payload.vxd\n[Legacy.NT]\nCopyFiles=@forbidden.sys\n[DestinationDirs]\nDefaultDestDir=11\n");
 mock_put("C:\\WINDOWS\\SYSTEM\\forbidden.sys","NT ONLY"); backup_worker(0);
 CHECK(!g.fatal); CHECK(g.requests==1); CHECK(g.warnings>0); CHECK(!is_file("C:\\DRVBAK\\PAR0004\\D1\\PACKAGE\\forbidden.sys"));
 /* An already-requested cancellation leaves a clearly interrupted result. */
 reset(); g.cancel=1; backup_worker(0); CHECK(g.device_done==0);
 s=mock_read("C:\\DRVBAK\\INT0005\\SINTESI.TXT"); CHECK(s&&strstr(s,"INTERROTTO DALL'UTENTE")); free(s);
 /* Report write failures set a fatal flag instead of reporting success. */
 reset(); mock_fail_write_to("FILES.CSV"); backup_worker(0); CHECK(g.fatal); CHECK(g.device_done==0); mock_fail_write_to("");
 CHECK(mock_done_count==0);
 printf("PASS: %u safety assertions using mocked Win32/registry APIs.\n",tests); return 0;
}
