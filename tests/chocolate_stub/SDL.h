/* tests/chocolate_ref.c: opl.c's OPL_Delay waits on an SDL mutex; the harness never calls it */
#ifndef CHOCOLATE_STUB_SDL_H
#define CHOCOLATE_STUB_SDL_H
typedef struct SDL_mutex SDL_mutex;
typedef struct SDL_cond SDL_cond;
static inline SDL_mutex *SDL_CreateMutex(void) { return 0; }
static inline SDL_cond *SDL_CreateCond(void) { return 0; }
static inline int SDL_LockMutex(SDL_mutex *m) { (void)m; return 0; }
static inline int SDL_UnlockMutex(SDL_mutex *m) { (void)m; return 0; }
static inline int SDL_CondSignal(SDL_cond *c) { (void)c; return 0; }
static inline int SDL_CondWait(SDL_cond *c, SDL_mutex *m) { (void)c; (void)m; return 0; }
static inline void SDL_DestroyMutex(SDL_mutex *m) { (void)m; }
static inline void SDL_DestroyCond(SDL_cond *c) { (void)c; }
#endif
