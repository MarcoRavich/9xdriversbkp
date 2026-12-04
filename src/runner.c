#include "advanced.h"
static HANDLE new_output(const char *name) { char path[260]; HANDLE h; if(!path_join(path,g.run,name)) { g.fatal=1; return 0; } h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(h==INVALID_HANDLE_VALUE) { report_error("RAPPORTO_NON_CREATO",path,GetLastError()); g.fatal=1; return 0; } return h; }
static void key_number(HANDLE file,const char *label,U32 value) { char n[16]; number(value,n); write_text(file,label); write_text(file,n); write_text(file,"\r\n"); }
static void timestamp(HANDLE h) { SYSTEMTIME t; char n[16]; GetLocalTime(&t); number(t.wYear,n); write_text(h,n); write_text(h,"-"); number(t.wMonth,n); write_text(h,n); write_text(h,"-"); number(t.wDay,n); write_text(h,n); write_text(h," "); number(t.wHour,n); write_text(h,n); write_text(h,":"); number(t.wMinute,n); write_text(h,n); write_text(h,":"); number(t.wSecond,n); write_text(h,n); write_text(h," (ora locale)\r\n"); }
static void close_output(HANDLE *h) { if(*h) { if(!FlushFileBuffers(*h)) g.fatal=1; if(!CloseHandle(*h)) g.fatal=1; *h=0; } }
DWORD WIN backup_worker(void *unused) {
 Device *d; char n[16],text[512]; HANDLE readme=0,summary=0; const char *state,*prefix; (void)unused;
 const char *manifest_header[]={"Driver_ID","INF","Sezione","Nome_installato","Sorgente","Backup_relativo","Esito","Byte","CRC32"};
 const char *driver_header[]={"Driver_ID","Chiave_classe","Descrizione","Produttore_dichiarato","Data","Versione","INF","Sezione_installazione","Origine","Esito","Cartella_relativa"};
 notify("Preparazione della cartella di lavoro WRKnnnn...");
 g.buffer=mem_alloc(16384); if(!g.buffer) goto done;
 if(!allocate_run(g.outbase,"BAK")) { g.fatal=1; report("BACKUP_NON_CREATO",g.outbase); goto done; }
 g.log=new_output("LOG.TXT"); if(!g.log) goto done;
 write_text(g.log,"DrvSave9x " APP_VERSION " - inizio: "); timestamp(g.log);
 report("INFO","Recupero best-effort: non certifica la reinstallabilita' dei pacchetti.");
 g.manifest=new_output("FILES.CSV"); g.inventory=new_output("DEVICES.CSV"); g.drivers=new_output("DRIVERS.CSV");
 if(g.fatal) goto done; csv_row(g.manifest,manifest_header,9); csv_row(g.drivers,driver_header,11);
 readme=new_output("LEGGIMI.TXT"); if(!readme) goto done;
 write_text(readme,
 "DrvSave9x " APP_VERSION " - backup di recupero per Windows 95/98/Me\r\n\r\n"
 "Leggere STATO.TXT, SINTESI.TXT, DRIVERS.CSV, FILES.CSV e LOG.TXT.\r\n"
 "MANIFEST.DSV contiene percorsi relativi, metadati, dimensioni e SHA-256.\r\n"
 "La presenza di IN_CORSO.TXT o l'assenza del manifest indica un'operazione\r\n"
 "non conclusa. Una cartella WRK non e' un backup completo.\r\n\r\n"
 "D<number>\\PACKAGE contiene INF originali e file ricostruiti secondo\r\n"
 "SourceDisksFiles/SourceDisksNames. D<number>\\AMBIG conserva candidati\r\n"
 "NON selezionati. RECUPERO conserva file da supporti/CAB e provenienza.\r\n"
 "I file di supporto possono avere una versione diversa da quella installata.\r\n\r\n"
 "COMPLETO indica solo il completamento delle richieste riconosciute senza\r\n"
 "avvisi; NON certifica completezza del setup originale o reinstallazione.\r\n"
 "Gli hash rilevano modifiche rispetto al manifest, non provano autenticita'.\r\n"
 "Nessuna verifica WHQL o firma digitale. Il fornitore e' quello dichiarato.\r\n\r\n"
 "Ricontrollare con DRVSAVE.EXE /verify /input CARTELLA /log FILE_NUOVO.\r\n"
 "Per preparare il ripristino usare /prepare: non esegue installer, non\r\n"
 "importa il registro e non copia file nelle cartelle di Windows.\r\n"
 "Installare solo attraverso un percorso validato sullo stesso sistema\r\n"
 "operativo e hardware, prima su un clone sacrificabile.\r\n"
 "CAB nativi: volumi singoli non compressi/MSZIP. Nessuna estrazione\r\n"
 "LZX, Quantum, CAB multivolume, SZDD/KWAJ o da VMM32.VXD.\r\n"
 "Gli inventari possono contenere identificativi e numeri seriali.\r\n"
 "Proteggere il backup. Non modificare la cartella durante l'esecuzione.\r\n");
 close_output(&readme);
 if(!g.devices&&!g.cancel) { notify("Lettura delle associazioni Enum e delle classi driver..."); enumerate_devices(); enrich_devices(); apply_filters(); }
 else { g.selected_count=0; for(d=g.devices;d;d=d->next) if(d->selected) ++g.selected_count; }
 write_inventory();
 if(!g.cancel&&!g.fatal&&!g.selected_count) { report("NESSUN_DRIVER_SELEZIONATO","Nessuna voce corrisponde alla selezione o ai filtri."); g.fatal=1; }
 if(g.cancel||g.fatal) goto done;
 number(g.selected_count,n); scopy(text,sizeof(text),"Voci driver selezionate: "); scat(text,sizeof(text),n); notify(text);
 notify("Indicizzazione dei file della cartella Windows..."); scan_directory(g.windows,0);
 if(opt.media_count) { notify("Indicizzazione dei supporti e dei CAB..."); media_index(); }
 number(g.filecount,n); scopy(text,sizeof(text),"File Windows indicizzati: "); scat(text,sizeof(text),n); notify(text);
 for(d=g.devices;d&&!g.cancel&&!g.fatal;d=d->next) if(d->selected) backup_device(d);
 done:
 g.current_device=0;
 if(*g.run&&g.log) {
  summary=new_output("SINTESI.TXT");
  if(summary) {
   const char *description=g.cancel?"INTERROTTO DALL'UTENTE":g.fatal?"ERRORE - BACKUP INCOMPLETO":(g.missing||g.ambiguous)?"TERMINATO CON ELEMENTI MANCANTI/AMBIGUI":g.warnings?"TERMINATO CON AVVISI":"TERMINATO - REINSTALLAZIONE NON COLLAUDATA";
   write_text(summary,"DrvSave9x " APP_VERSION "\r\nStato: "); write_text(summary,description); write_text(summary,"\r\nFine: "); timestamp(summary);
   write_text(summary,"I percorsi Backup degli inventari sono relativi a questa cartella.\r\n");
   key_number(summary,"Voci driver individuate: ",g.devicecount); key_number(summary,"Voci selezionate: ",g.selected_count); key_number(summary,"Voci elaborate: ",g.device_done);
   key_number(summary,"File indicizzati: ",g.filecount); key_number(summary,"Richieste CopyFiles: ",g.requests); key_number(summary,"File copiati e verificati: ",g.copied);
   key_number(summary,"Elementi mancanti/errori: ",g.missing); key_number(summary,"Richieste ambigue: ",g.ambiguous); key_number(summary,"Avvisi: ",g.warnings);
   write_text(summary,"\r\nConsultare tutti gli inventari e LOG.TXT.\r\nNon e' una garanzia di reinstallazione o un'immagine del sistema.\r\n");
  }
  close_output(&summary); report("INFO","Fine della copia; finalizzazione e hash del manifest.");
 }
 close_output(&readme); close_output(&g.manifest); close_output(&g.inventory); close_output(&g.drivers); close_output(&g.log);
 state=g.cancel?"INTERROTTO":g.fatal?"ERRORE":(g.missing||g.ambiguous||g.warnings)?"PARZIALE":"COMPLETO";
 for(d=g.devices;d;d=d->next) if(d->selected&&!same(d->state,"COPIATO_NON_COLLAUDATO")&&same(state,"COMPLETO")) state="PARZIALE";
 prefix=same(state,"COMPLETO")?"BAK":same(state,"PARZIALE")?"PAR":same(state,"INTERROTTO")?"INT":"ERR";
 if(*g.run&&g.run_id&&!finalize_run(state,prefix)) { g.fatal=1; notify("Finalizzazione non riuscita: conservata cartella WRK incompleta."); }
 g.exit_code=g.cancel?EXIT_CANCEL:g.fatal?EXIT_ERROR:same(state,"COMPLETO")?EXIT_OK:EXIT_PARTIAL;
 finish_resources();
 return (DWORD)g.exit_code;
}
