#pragma once
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef HANDLE pthread_mutex_t;

static inline int pthread_mutex_init(pthread_mutex_t* m, void*) {
    *m = CreateMutex(NULL, FALSE, NULL);
    return *m ? 0 : -1;
}

static inline int pthread_mutex_lock(pthread_mutex_t* m) {
    return WaitForSingleObject(*m, INFINITE) == WAIT_OBJECT_0 ? 0 : -1;
}

static inline int pthread_mutex_trylock(pthread_mutex_t* m) {
    DWORD res = WaitForSingleObject(*m, 0);
    return (res == WAIT_OBJECT_0) ? 0 : 1;
}

static inline int pthread_mutex_unlock(pthread_mutex_t* m) {
    return ReleaseMutex(*m) ? 0 : -1;
}

static inline int pthread_mutex_destroy(pthread_mutex_t* m) {
    return CloseHandle(*m) ? 0 : -1;
}

#ifdef __cplusplus
}
#endif
