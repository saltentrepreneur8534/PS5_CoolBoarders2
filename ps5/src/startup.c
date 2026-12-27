/*
 * Cool Boarders 2 for PlayStation 5 - early startup + direct-write diagnostics.
 */
#include <SDL3/SDL_stdinc.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "platform.h"

#define PS5_BOOT_LOG "/app0/userdata/boot.log"

static void
ps5_diag_write_raw(const char *buf, size_t len)
{
   int fd = open(PS5_BOOT_LOG, O_WRONLY | O_CREAT | O_APPEND, 0666);
   if (fd >= 0) {
      (void)write(fd, buf, len);
      close(fd);
   }
}

void
ps5_diag_note(const char *fmt, ...)
{
   char buf[512];
   va_list ap;
   va_start(ap, fmt);
   int n = vsnprintf(buf, sizeof(buf) - 2, fmt, ap);
   va_end(ap);
   if (n < 0) return;
   if ((size_t)n > sizeof(buf) - 2) n = (int)(sizeof(buf) - 2);
   if (n == 0 || buf[n - 1] != '\n') buf[n++] = '\n';
   ps5_diag_write_raw(buf, (size_t)n);
}

static void ps5_startup(void);

static void
ps5_diag_sig_handler(int sig)
{
   ps5_diag_note("[CRASH] signal=%d ps5_startup=%p", sig, (void *)&ps5_startup);
   void **fp = (void **)__builtin_frame_address(0);
   for (int depth = 0; depth < 16 && fp; ++depth) {
      uintptr_t fpa = (uintptr_t)fp;
      if (fpa < 0x10000u || (fpa & 7u) != 0) break;
      void *ret = fp[1];
      void **next = (void **)fp[0];
      ps5_diag_note("[BT %02d] ret=%p (delta=%+lld)",
                    depth, ret, (long long)((uintptr_t)ret - (uintptr_t)&ps5_startup));
      uintptr_t na = (uintptr_t)next;
      if (na <= fpa || (na - fpa) > 0x1000000u) break;
      fp = next;
   }
   _exit(128 + sig);
}

void
ps5_diag_install_signals(void)
{
   signal(SIGSEGV, ps5_diag_sig_handler);
   signal(SIGBUS,  ps5_diag_sig_handler);
   signal(SIGILL,  ps5_diag_sig_handler);
   signal(SIGABRT, ps5_diag_sig_handler);
   signal(SIGFPE,  ps5_diag_sig_handler);
}

static void
ps5_diag_atexit(void)
{
   ps5_diag_note("[atexit] process exiting normally");
}

static void
set_env_both(const char *name, const char *value, int overwrite)
{
   setenv(name, value, overwrite);
   SDL_SetEnvironmentVariable(SDL_GetEnvironment(), name, value, overwrite != 0);
}

__attribute__((constructor)) static void
ps5_startup(void)
{
   platform_init(PS5_TITLE_NAME);
   mkdir("/app0/saves", 0777);
   mkdir("/app0/userdata", 0777);
   mkdir("/app0/userdata/tmp", 0777);
   mkdir("/app0/userdata/cache", 0777);
   mkdir("/app0/userdata/config", 0777);
   mkdir("/app0/userdata/data", 0777);
   mkdir("/app0/userdata/screenshots", 0777);
   chmod("/app0/userdata/screenshots", 0777);

   int fd = open(PS5_BOOT_LOG, O_WRONLY | O_CREAT | O_TRUNC, 0666);
   if (fd >= 0) close(fd);

   ps5_diag_install_signals();
   atexit(ps5_diag_atexit);

   set_env_both("HOME",            "/app0/userdata",        0);
   set_env_both("TMPDIR",          "/app0/userdata/tmp",    0);
   set_env_both("XDG_CACHE_HOME",  "/app0/userdata/cache",  0);
   set_env_both("XDG_CONFIG_HOME", "/app0/userdata/config", 0);
   set_env_both("XDG_DATA_HOME",   "/app0/userdata/data",   0);
   set_env_both("PSX_NO_LAUNCHER", "1",                     0);

   ps5_diag_note("[startup] entered ps5_startup=%p", (void *)&ps5_startup);
   ps5_diag_note("[startup] access game.toml=%d openbios=%d cue=%d",
                 access("/app0/game.toml", R_OK),
                 access("/app0/bios/openbios.bin", R_OK),
                 access("/app0/disc/Cool Boarders 2 (USA).cue", R_OK));

   FILE *file = fopen("/app0/env.txt", "r");
   if (file) {
      char line[512];
      while (fgets(line, sizeof line, file)) {
         line[strcspn(line, "\r\n")] = 0;
         char *equals = strchr(line, '=');
         if (line[0] == '#' || !equals || equals == line)
            continue;
         *equals = 0;
         set_env_both(line, equals + 1, 1);
         ps5_diag_note("[startup] env.txt: %s=%s", line, equals + 1);
      }
      fclose(file);
   }
}
