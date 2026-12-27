/*
 * DevilutionX for the PlayStation 5 - libc names no module a title loads exports.
 *
 * The SDK's stubs let these link, but the import is null at run time and its
 * first call jumps to address 0. tools/link-title.sh binds each name to its
 * ps5dl_ answer here (its `shims` list must name every function below).
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>

/* Nothing a title writes to is a terminal: its output goes to klog. */
int
ps5dl_isatty(int fd)
{
   (void)fd;
   errno = ENOTTY;
   return 0;
}

/* One user, and no privilege to drop (SDL asks whether the process is setuid). */
int
ps5dl_getresuid(unsigned *real, unsigned *effective, unsigned *saved)
{
   *real = *effective = *saved = 0;
   return 0;
}

int
ps5dl_getresgid(unsigned *real, unsigned *effective, unsigned *saved)
{
   *real = *effective = *saved = 0;
   return 0;
}

/* No list of loaded modules to walk (Borealis's crash report names the module
 * of each frame with it): it reports addresses, which run-title.py symbolises. */
int
ps5dl_dl_iterate_phdr(int (*callback)(void *, unsigned long, void *), void *data)
{
   (void)callback;
   (void)data;
   return 0;
}

/* Files belong to no one in particular. */
int
ps5dl_fchown(int fd, unsigned owner, unsigned group)
{
   (void)fd;
   (void)owner;
   (void)group;
   return 0;
}

/* A title is one process: nothing can be started from it (SDL's process API,
 * Borealis's "restart" and "open a URL"). */
int
ps5dl_fork(void)
{
   errno = ENOSYS;
   return -1;
}

int
ps5dl_vfork(void)
{
   errno = ENOSYS;
   return -1;
}

int
ps5dl_setsid(void)
{
   errno = ENOSYS;
   return -1;
}

/* FreeBSD's _PC_NAME_MAX and _PC_PATH_MAX; no other limit is known. */
long
ps5dl_pathconf(const char *path, int name)
{
   (void)path;
   switch (name) {
   case 4:
      return 255;
   case 5:
      return 1024;
   default:
      errno = EINVAL;
      return -1;
   }
}

/* The network is not used: addresses have no names. */
int
ps5dl_getnameinfo(const void *address, unsigned length, char *host, unsigned host_size, char *service,
                  unsigned service_size, int flags)
{
   (void)address;
   (void)length;
   (void)host;
   (void)host_size;
   (void)service;
   (void)service_size;
   (void)flags;
   return 4; /* EAI_FAIL */
}

const char *
ps5dl_gai_strerror(int code)
{
   (void)code;
   return "name resolution is not available";
}

/* lstat does not work for a title (anything but a missing file's ENOENT made
 * std::filesystem::symlink_status report an occupied path, so Aurora refused to
 * create the memory card's save, and SQLite refused to open its databases). A
 * title's folders hold no symbolic links: stat answers the same. */
struct stat;
int stat(const char *path, struct stat *out);

int
ps5dl_lstat(const char *path, struct stat *out)
{
   return stat(path, out);
}

/* No /tmp for a title: a scratch file in its own folder, gone when it is closed. */
#include <stdio.h>
#include <unistd.h>

FILE *
ps5dl_tmpfile(void)
{
   static int serial;
   char path[64];
   snprintf(path, sizeof path, "/app0/userdata/.tmp-%d", __atomic_fetch_add(&serial, 1, __ATOMIC_RELAXED));
   FILE *file = fopen(path, "w+");
   if (file)
      unlink(path);
   return file;
}

/* ------------------------------------------------------------------ the clock
 * clock_gettime is a system call on the console (about a microsecond: a sampled
 * render thread spent a fifth of its busy time in it, for the runtime's own
 * profiler, which timestamps every operation and is "cheap enough to stay on"
 * where the clock is read in user space). The monotonic clocks are served here
 * from the CPU's timestamp counter instead: anchored to the kernel's clock,
 * anchored again once a second (so a deadline computed from this clock and
 * handed to the kernel, as a timed wait is, stays within microseconds), with
 * the counter's rate measured between anchors, and never going backwards.
 * Every other clock is the kernel's.
 *
 * This belongs in the platform layer (PS5_PayloadSDK), for every title: it is
 * here until it is there. */
#include <stdatomic.h>
#include <stdint.h>
#include <time.h>

int sceKernelClockGettime(int clock, struct timespec *out);
uint64_t sceKernelGetTscFrequency(void);

#define PS5_CLOCK_MONOTONIC 4
#define PS5_CLOCK_MONOTONIC_PRECISE 11
#define PS5_CLOCK_MONOTONIC_FAST 12

static _Atomic uint32_t clock_sequence;      /* odd while an anchor is being written */
static atomic_flag clock_anchoring = ATOMIC_FLAG_INIT;
static uint64_t clock_anchor_tsc, clock_anchor_ns, clock_anchor_kernel_ns, clock_rate;
static _Atomic uint64_t clock_next_anchor;   /* in counter ticks; 0 before the first */
static _Atomic uint64_t clock_last_ns;

static uint64_t
clock_kernel_ns(void)
{
   struct timespec t;
   sceKernelClockGettime(PS5_CLOCK_MONOTONIC, &t);
   return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

static void
clock_anchor(void)
{
   if (atomic_flag_test_and_set(&clock_anchoring))
      return; /* another thread is at it */
   const uint64_t kernel = clock_kernel_ns();
   const uint64_t tsc = __builtin_ia32_rdtsc();
   uint64_t rate = clock_rate ? clock_rate : sceKernelGetTscFrequency();
   uint64_t now = kernel;
   if (clock_anchor_tsc) {
      const uint64_t ticks = tsc - clock_anchor_tsc, ns = kernel - clock_anchor_kernel_ns;
      if (ns > 500000000ull) {
         /* the counter's rate as the kernel's clock saw it; a wild value (a counter that
          * differs between cores) is not taken */
         const uint64_t measured = (uint64_t)((unsigned __int128)ticks * 1000000000ull / ns);
         if (measured > rate - rate / 100 && measured < rate + rate / 100)
            rate = measured;
      }
      const uint64_t estimate = clock_anchor_ns + (uint64_t)((unsigned __int128)ticks * 1000000000ull / clock_rate);
      if (estimate > now)
         now = estimate; /* never backwards: the kernel's clock catches up */
   }
   atomic_fetch_add(&clock_sequence, 1);
   clock_anchor_tsc = tsc;
   clock_anchor_ns = now;
   clock_anchor_kernel_ns = kernel;
   clock_rate = rate;
   atomic_fetch_add(&clock_sequence, 1);
   atomic_store(&clock_next_anchor, tsc + rate);
   atomic_flag_clear(&clock_anchoring);
}

int
ps5dl_clock_gettime(int clock, struct timespec *out)
{
   if (clock != PS5_CLOCK_MONOTONIC && clock != PS5_CLOCK_MONOTONIC_PRECISE && clock != PS5_CLOCK_MONOTONIC_FAST)
      return sceKernelClockGettime(clock, out) == 0 ? 0 : -1;
   uint64_t ns;
   for (;;) {
      const uint64_t tsc = __builtin_ia32_rdtsc();
      if (tsc >= atomic_load_explicit(&clock_next_anchor, memory_order_relaxed))
         clock_anchor();
      const uint32_t sequence = atomic_load(&clock_sequence);
      if (sequence & 1)
         continue;
      const uint64_t anchor_tsc = clock_anchor_tsc, anchor_ns = clock_anchor_ns, rate = clock_rate;
      if (atomic_load(&clock_sequence) != sequence || !rate)
         continue;
      const uint64_t ticks = tsc >= anchor_tsc ? tsc - anchor_tsc : 0;
      ns = anchor_ns + (uint64_t)((unsigned __int128)ticks * 1000000000ull / rate);
      break;
   }
   uint64_t last = atomic_load_explicit(&clock_last_ns, memory_order_relaxed);
   while (ns > last && !atomic_compare_exchange_weak(&clock_last_ns, &last, ns)) {
   }
   if (ns < last)
      ns = last;
   out->tv_sec = (time_t)(ns / 1000000000ull);
   out->tv_nsec = (long)(ns % 1000000000ull);
   return 0;
}

#include <errno.h>

int
ps5dl_nice(int inc)
{
   (void)inc;
   return 0;
}

int
ps5dl_execl(const char *path, const char *arg, ...)
{
   (void)path;
   (void)arg;
   errno = ENOSYS;
   return -1;
}

#include <fcntl.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>

int
ps5dl_link(const char *oldpath, const char *newpath)
{
   (void)oldpath;
   (void)newpath;
   errno = ENOSYS;
   return -1;
}

int
ps5dl_symlink(const char *target, const char *linkpath)
{
   (void)target;
   (void)linkpath;
   errno = ENOSYS;
   return -1;
}

ssize_t
ps5dl_readlink(const char *path, char *buf, size_t bufsiz)
{
   (void)path;
   (void)buf;
   (void)bufsiz;
   errno = EINVAL;
   return -1;
}

int
ps5dl_setpgid(int pid, int pgid)
{
   (void)pid;
   (void)pgid;
   return 0;
}

int
ps5dl_mkstemp(char *tmpl)
{
   static _Atomic unsigned int counter = 0;
   static const char chars[] = "0123456789abcdefghijklmnopqrstuvwxyz";
   if (!tmpl) {
      errno = EINVAL;
      return -1;
   }
   size_t len = strlen(tmpl);
   if (len < 6 || memcmp(tmpl + len - 6, "XXXXXX", 6) != 0) {
      errno = EINVAL;
      return -1;
   }
   char *xs = tmpl + len - 6;
   unsigned int pid = (unsigned int)getpid();
   for (int attempt = 0; attempt < 128; ++attempt) {
      unsigned int v = atomic_fetch_add(&counter, 1u) ^ (pid * 2654435761u) ^ ((unsigned int)attempt * 40503u);
      for (int i = 0; i < 6; ++i) {
         xs[i] = chars[v % 36u];
         v /= 36u;
      }
      int fd = open(tmpl, O_RDWR | O_CREAT | O_EXCL, 0600);
      if (fd >= 0) return fd;
      if (errno != EEXIST) return -1;
   }
   errno = EEXIST;
   return -1;
}

#include <stdlib.h>

static char ps5_cwd_buf[1024] = "/app0";

char *
ps5dl_getcwd(char *buf, size_t size)
{
   size_t len = strlen(ps5_cwd_buf) + 1;
   if (!buf) {
      size_t alloc_sz = size > len ? size : len;
      buf = (char *)malloc(alloc_sz);
      if (!buf) {
         errno = ENOMEM;
         return NULL;
      }
      memcpy(buf, ps5_cwd_buf, len);
      return buf;
   }
   if (size == 0) {
      errno = EINVAL;
      return NULL;
   }
   if (size < len) {
      errno = ERANGE;
      return NULL;
   }
   memcpy(buf, ps5_cwd_buf, len);
   return buf;
}

int
ps5dl_chdir(const char *path)
{
   if (!path || !path[0]) {
      errno = ENOENT;
      return -1;
   }
   char next[1024];
   if (path[0] == '/') {
      if (strlen(path) >= sizeof(next)) {
         errno = ENAMETOOLONG;
         return -1;
      }
      strcpy(next, path);
   } else {
      int n = snprintf(next, sizeof(next), "%s/%s", ps5_cwd_buf, path);
      if (n < 0 || (size_t)n >= sizeof(next)) {
         errno = ENAMETOOLONG;
         return -1;
      }
   }
   if (access(next, F_OK) != 0)
      return -1;
   strcpy(ps5_cwd_buf, next);
   return 0;
}

#include <sys/resource.h>

int
ps5dl_execv(const char *path, char *const argv[])
{
   (void)path;
   (void)argv;
   errno = ENOSYS;
   return -1;
}

int
ps5dl_getrusage(int who, struct rusage *usage)
{
   (void)who;
   if (usage)
      memset(usage, 0, sizeof(*usage));
   return 0;
}

int
ps5dl_setitimer(int which, const void *new_val, void *old_val)
{
   (void)which;
   (void)new_val;
   (void)old_val;
   errno = ENOSYS;
   return -1;
}

int
ps5dl_accept(int fd, void *addr, unsigned *addrlen)
{
   (void)fd;
   (void)addr;
   (void)addrlen;
   errno = ENOSYS;
   return -1;
}

int
ps5dl_bind(int fd, const void *addr, unsigned addrlen)
{
   (void)fd;
   (void)addr;
   (void)addrlen;
   errno = ENOSYS;
   return -1;
}

int
ps5dl_listen(int fd, int backlog)
{
   (void)fd;
   (void)backlog;
   errno = ENOSYS;
   return -1;
}

int
ps5dl_setsockopt(int fd, int level, int optname, const void *optval, unsigned optlen)
{
   (void)fd;
   (void)level;
   (void)optname;
   (void)optval;
   (void)optlen;
   errno = ENOSYS;
   return -1;
}
