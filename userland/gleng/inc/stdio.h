#ifndef GX_STDIO
#define GX_STDIO
#include <stddef.h>
#include <stdarg.h>
typedef struct __sFILE FILE; extern FILE *__stdoutp,*__stderrp,*__stdinp;
#define stdout __stdoutp
#define stderr __stderrp
#define stdin __stdinp
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define BUFSIZ 1024
#define FILENAME_MAX 1024
int printf(const char*,...),fprintf(FILE*,const char*,...),sprintf(char*,const char*,...),snprintf(char*,size_t,const char*,...),vsnprintf(char*,size_t,const char*,va_list),vsprintf(char*,const char*,va_list),vfprintf(FILE*,const char*,va_list),vprintf(const char*,va_list),sscanf(const char*,const char*,...),fscanf(FILE*,const char*,...);
FILE *fopen(const char*,const char*); int fclose(FILE*),fflush(FILE*),fputs(const char*,FILE*),puts(const char*),fputc(int,FILE*),putc(int,FILE*),putchar(int),fgetc(FILE*),getc(FILE*),ungetc(int,FILE*),fseek(FILE*,long,int),feof(FILE*),ferror(FILE*),remove(const char*),fileno(FILE*); long ftell(FILE*); void rewind(FILE*); void perror(const char*); char *fgets(char*,int,FILE*); size_t fread(void*,size_t,size_t,FILE*),fwrite(const void*,size_t,size_t,FILE*);
#endif
