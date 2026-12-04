#ifndef MOCK_WIN32_H
#define MOCK_WIN32_H
#include "../src/advanced.h"
void mock_init(const char *root);
void mock_clear_registry(void);
void mock_value(const char *key,const char *name,const char *value);
void mock_multisz(const char *key,const char *name,const char *value,DWORD size);
void mock_putn(const char *path,const void *data,DWORD size);
void mock_put(const char *path,const char *data);
char *mock_read(const char *path);
void mock_fail_flush_to(const char *name);
void mock_fail_move(int enabled);
void mock_mutate_on_write(const char *destination,const char *source,const char *replacement);
void mock_cancel_on_write(const char *destination);
void mock_alias(const char *short_name,const char *long_name);
void mock_fail_write_to(const char *name);
extern unsigned mock_done_count;
#endif
