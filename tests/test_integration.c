#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mock_win32.h"
static unsigned tests;
#define CHECK(x) do { ++tests; if(!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); exit(1); } }while(0)
static void reset(int orphans) { memset(&g,0,sizeof(g)); g_heap=GetProcessHeap(); strcpy(g.windows,"C:\\WINDOWS"); strcpy(g.system,"C:\\WINDOWS\\SYSTEM"); strcpy(g.outbase,"C:\\DRVBAK"); g.include_orphans=orphans; }
static void content(const char *path,const char *expected) { char *s=mock_read(path); CHECK(s!=0); CHECK(!strcmp(s,expected)); free(s); }
int main(void) {
 char temporary[]="build/9xdriversbkp-integration-XXXXXX",dest[260],*s; U32 size,crc; HKEY hk;
 CHECK(mkdtemp(temporary)!=0); mock_init(temporary); mock_clear_registry(); reset(0);
 mock_put("C:\\WINDOWS\\INF\\OTHER\\sample.inf",
 "[Version]\nSignature=\"$CHICAGO$\"\nLayoutFile=layout.inf\nCatalogFile=sample.cat\n"
 "[Strings]\nList=\"Payload\"\n[Install]\nNeeds=Shared\nInclude=shared.inf\nCopyFiles=%List%,@direct.vxd,\\\n @last.sys\n"
 "[Install.NT]\nCopyFiles=@ntonly.sys\n[Payload]\ninstalled.vxd,source.vxd,,0\nunamb.dll\nsame.dll\nmissing.sys\nduplicate.dll\n"
 "[DestinationDirs]\nPayload=11\nDefaultDestDir=11\n");
 mock_put("C:\\WINDOWS\\INF\\layout.inf",
 "[Version]\nSignature=\"$CHICAGO$\"\n[SourceDisksFiles]\nsource.vxd=1,bin\ndirect.vxd=1\nlast.sys=1\nunamb.dll=1\nsame.dll=1\nmissing.sys=1\nduplicate.dll=1\n[SourceDisksNames]\n1=\"Test disk\",tagfile,,\\media\n");
 mock_put("C:\\WINDOWS\\INF\\shared.inf",
 "[Version]\nSignature=\"$CHICAGO$\"\n[Shared]\nCopyFiles=@share.dll\nNeeds=Shared\n[DestinationDirs]\nDefaultDestDir=11\n[SourceDisksFiles]\nshare.dll=1\n[SourceDisksNames]\n1=\"Disk\",,,\\shared\n");
 mock_put("C:\\WINDOWS\\INF\\sample.cat","catalog");
 mock_put("C:\\WINDOWS\\SYSTEM\\installed.vxd","RENAMED CONTENT");
 mock_put("C:\\WINDOWS\\SYSTEM\\direct.vxd","DIRECT"); mock_put("C:\\WINDOWS\\SYSTEM\\last.sys","CONTINUATION");
 mock_put("C:\\WINDOWS\\ODD\\unamb.dll","UNIQUE FALLBACK");
 mock_put("C:\\WINDOWS\\SYSTEM\\same.dll","CORRECT EXACT"); mock_put("C:\\WINDOWS\\OTHER\\same.dll","WRONG DUPLICATE");
 mock_put("C:\\WINDOWS\\A\\duplicate.dll","AMBIG ONE"); mock_put("C:\\WINDOWS\\B\\duplicate.dll","AMBIG TWO");
 mock_put("C:\\WINDOWS\\SYSTEM\\share.dll","SHARED DEPENDENCY"); mock_put("C:\\WINDOWS\\SYSTEM\\ntonly.sys","MUST NOT BE COPIED");
 mock_put("C:\\WINDOWS\\INF\\orphan.inf","[Version]\nSignature=\"$CHICAGO$\"\n[Only]\nAddReg=Settings\n");
 mock_value("Enum\\PCI\\DEV1\\0000","Driver","MEDIA\\0000"); mock_value("Enum\\PCI\\DEV1\\0000","DeviceDesc","Test PCI");
 mock_multisz("Enum\\PCI\\DEV1\\0000","HardwareID","PCI\\TEST\0PCI\\ALT\0\0",19);
 mock_value("Enum\\USB\\DEV2\\0000","Driver","MEDIA\\0000"); mock_value("Enum\\USB\\DEV2\\0000","DeviceDesc","Test USB");
 mock_value(CLASS_ROOT "\\MEDIA\\0000","DriverDesc","Test driver"); mock_value(CLASS_ROOT "\\MEDIA\\0000","ProviderName","=FORMULA");
 mock_value(CLASS_ROOT "\\MEDIA\\0000","InfPath","sample.inf"); mock_value(CLASS_ROOT "\\MEDIA\\0000","InfSection","Install");
 mock_value(CLASS_ROOT "\\NetTrans\\0001","InfPath","orphan.inf"); mock_value(CLASS_ROOT "\\NetTrans\\0001","InfSection","Only");
 CHECK(normalize_destination("C:\\DRVBAK",dest)); CHECK(!normalize_destination("C:\\WINDOWS\\BACKUP",dest)); CHECK(!normalize_destination("relative",dest));
 backup_worker(0);
 CHECK(mock_done_count==0); CHECK(!g.fatal); CHECK(g.devicecount==1); CHECK(g.device_done==1); CHECK(g.missing==1); CHECK(g.ambiguous==1); CHECK(g.requests==8);
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\bin\\source.vxd","RENAMED CONTENT");
 CHECK(!is_file("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\bin\\installed.vxd"));
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\direct.vxd","DIRECT");
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\last.sys","CONTINUATION");
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\same.dll","CORRECT EXACT");
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\unamb.dll","UNIQUE FALLBACK");
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\shared\\share.dll","SHARED DEPENDENCY");
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\sample.cat","catalog");
 CHECK(!is_file("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\duplicate.dll"));
 CHECK(!is_file("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\ntonly.sys"));
 CHECK(is_file("C:\\DRVBAK\\PAR0001\\D1\\AMBIG\\R8\\C1\\duplicate.dll"));
 CHECK(is_file("C:\\DRVBAK\\PAR0001\\D1\\AMBIG\\R8\\C2\\duplicate.dll"));
 s=mock_read("C:\\DRVBAK\\PAR0001\\DRIVERS.CSV"); CHECK(s&&strstr(s,"PARTIAL")&&strstr(s,"'=FORMULA")); free(s);
 s=mock_read("C:\\DRVBAK\\PAR0001\\DEVICES.CSV"); CHECK(s&&strstr(s,"Test PCI")&&strstr(s,"Test USB")); free(s);
 s=mock_read("C:\\DRVBAK\\PAR0001\\SUMMARY.TXT"); CHECK(s&&strstr(s,"MISSING OR AMBIGUOUS")); free(s);
 reset(1); backup_worker(0); CHECK(!g.fatal); CHECK(g.devicecount==2); CHECK(!strcmp(g.run,"C:\\DRVBAK\\PAR0002"));
 s=mock_read("C:\\DRVBAK\\PAR0002\\DRIVERS.CSV"); CHECK(s&&strstr(s,"INF_ONLY")&&strstr(s,"NetTrans")); free(s);
 /* The original run is not overwritten. */
 content("C:\\DRVBAK\\PAR0001\\D1\\PACKAGE\\media\\same.dll","CORRECT EXACT");
 /* Conflicting copies are rejected, partial writes removed, originals unchanged. */
 reset(0); g.buffer=mem_alloc(16384); CHECK(g.buffer!=0);
 mock_put("C:\\COPYTEST\\existing.vxd","DIFFERENT");
 CHECK(copy_verified("C:\\WINDOWS\\SYSTEM\\direct.vxd","C:\\COPYTEST\\existing.vxd",&size,&crc)==0);
 content("C:\\COPYTEST\\existing.vxd","DIFFERENT");
 CHECK(copy_verified("C:\\WINDOWS\\SYSTEM\\direct.vxd","C:\\COPYTEST\\ok.vxd",&size,&crc)==1);
 CHECK(size==6); CHECK(crc==(crc_update(0xffffffffU,"DIRECT",6)^0xffffffffU));
 CHECK(copy_verified("C:\\WINDOWS\\SYSTEM\\direct.vxd","C:\\COPYTEST\\ok.vxd",&size,&crc)==2);
 mock_fail_write_to("failure.vxd");
 CHECK(copy_verified("C:\\WINDOWS\\SYSTEM\\direct.vxd","C:\\COPYTEST\\failure.vxd",&size,&crc)==0);
 CHECK(!is_file("C:\\COPYTEST\\failure.vxd")); mock_fail_write_to("");
 content("C:\\WINDOWS\\SYSTEM\\direct.vxd","DIRECT");
 g.cancel=1; CHECK(copy_verified("C:\\WINDOWS\\SYSTEM\\direct.vxd","C:\\COPYTEST\\cancel.vxd",&size,&crc)==0); CHECK(!is_file("C:\\COPYTEST\\cancel.vxd"));
 mem_free(g.buffer); g.buffer=0;
 /* Registry values must not be silently truncated. */
 mock_value("Test","Long","ABCD"); CHECK(RegOpenKeyExA(HKEY_LOCAL_MACHINE,"Test",0,KEY_READ,&hk)==0);
 { char b[4]; CHECK(!read_registry(hk,"Long",b,sizeof(b))); CHECK(!b[0]); }
 printf("PASS: %u integration assertions using mocked Win32/registry APIs.\n",tests);
 printf("Fixture output: %s\n",temporary); return 0;
}
