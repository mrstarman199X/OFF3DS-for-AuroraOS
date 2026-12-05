/* Single-thread compatibility layer for OFF's AuroraOS build.
 * EasyRPG and its bundled pixman/libretro support use pthread primitives for
 * cache guards and optional worker helpers. This target runs the game loop on
 * one ARM9 thread, so all synchronization is deliberately non-blocking.
 * Do not enable EasyRPG background workers on this backend.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <pthread.h>
#include <errno.h>
#include <stddef.h>

#define OFF_THREAD_KEYS 32

typedef struct {
    int used;
    void (*destructor)(void *);
    void *value;
} OffThreadKey;

static OffThreadKey off_keys[OFF_THREAD_KEYS];
static unsigned off_next_key;

int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr) {
    (void)mutex; (void)attr; return 0;
}
int pthread_mutex_destroy(pthread_mutex_t *mutex) { (void)mutex; return 0; }
int pthread_mutex_lock(pthread_mutex_t *mutex) { (void)mutex; return 0; }
int pthread_mutex_trylock(pthread_mutex_t *mutex) { (void)mutex; return 0; }
int pthread_mutex_unlock(pthread_mutex_t *mutex) { (void)mutex; return 0; }

int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr) {
    (void)cond; (void)attr; return 0;
}
int pthread_cond_destroy(pthread_cond_t *cond) { (void)cond; return 0; }
int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex) {
    (void)cond; (void)mutex; return 0;
}
int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                           const struct timespec *abstime) {
    (void)cond; (void)mutex; (void)abstime; return 0;
}
int pthread_cond_signal(pthread_cond_t *cond) { (void)cond; return 0; }
int pthread_cond_broadcast(pthread_cond_t *cond) { (void)cond; return 0; }

/* Keep once-state out of pthread_once_t itself: Aurora's bundled
 * newlib headers expose different pthread_once_t layouts across SDK builds.
 * The port is single-threaded, so pointer identity is sufficient. */
#define OFF_ONCE_SLOTS 128
static pthread_once_t *off_once_done[OFF_ONCE_SLOTS];

int pthread_once(pthread_once_t *once, void (*routine)(void)) {
    if (!once || !routine) return EINVAL;
    for (unsigned i = 0; i < OFF_ONCE_SLOTS; ++i) {
        if (off_once_done[i] == once) return 0;
    }
    for (unsigned i = 0; i < OFF_ONCE_SLOTS; ++i) {
        if (!off_once_done[i]) {
            off_once_done[i] = once; /* set before call to handle re-entry */
            routine();
            return 0;
        }
    }
    /* There are no worker threads; avoid rerunning an initializer if the
     * small table is exhausted. */
    return EAGAIN;
}

int pthread_key_create(pthread_key_t *key, void (*destructor)(void *)) {
    if (!key) return EINVAL;
    for (unsigned n = 0; n < OFF_THREAD_KEYS; ++n) {
        unsigned i = (off_next_key + n) % OFF_THREAD_KEYS;
        if (!off_keys[i].used) {
            off_keys[i].used = 1;
            off_keys[i].destructor = destructor;
            off_keys[i].value = NULL;
            *key = (pthread_key_t)i;
            off_next_key = (i + 1u) % OFF_THREAD_KEYS;
            return 0;
        }
    }
    return EAGAIN;
}
int pthread_key_delete(pthread_key_t key) {
    unsigned i = (unsigned)key;
    if (i >= OFF_THREAD_KEYS || !off_keys[i].used) return EINVAL;
    off_keys[i].used = 0;
    off_keys[i].destructor = NULL;
    off_keys[i].value = NULL;
    return 0;
}
void *pthread_getspecific(pthread_key_t key) {
    unsigned i = (unsigned)key;
    return i < OFF_THREAD_KEYS && off_keys[i].used ? off_keys[i].value : NULL;
}
int pthread_setspecific(pthread_key_t key, const void *value) {
    unsigned i = (unsigned)key;
    if (i >= OFF_THREAD_KEYS || !off_keys[i].used) return EINVAL;
    off_keys[i].value = (void *)value;
    return 0;
}

/* There are no worker threads on this port. Fail creation explicitly instead
 * of pretending that a worker is running and leaving a join waiting forever. */
int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                   void *(*start_routine)(void *), void *arg) {
    (void)thread; (void)attr; (void)start_routine; (void)arg; return ENOSYS;
}
int pthread_join(pthread_t thread, void **retval) {
    (void)thread; (void)retval; return ENOSYS;
}
int pthread_detach(pthread_t thread) { (void)thread; return ENOSYS; }
pthread_t pthread_self(void) { return (pthread_t)1; }
int pthread_equal(pthread_t a, pthread_t b) { return a == b; }
