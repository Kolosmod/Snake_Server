#ifndef CLIENT_H
#define CLIENT_H

#include <pthread.h>
#include <termios.h>
#include <stddef.h>

#define FIFO_C2S "/tmp/fifo_c2s"
#define FIFO_S2C "/tmp/fifo_s2c"

#define MAX_TEL0 1000
#define MAX_PREKAZOK 10

typedef struct { int x, y; } Bod;

typedef enum { STOP = 0, VLAVO, VPRAVO, HORE, DOLE } Smer;

typedef struct {
    Bod hlava;
    Bod telo[MAX_TEL0];
    int dlzka;
    Smer smer;
    Bod ovocie;
} Hadik;

typedef struct {
    int sirka, vyska;
    Bod prekazky[MAX_PREKAZOK];
    int pocet_prekazok;
    int koniec;
    int skore;
    int pauza;
} Hra;

typedef struct {
    Hra hra;
    Hadik hadik;
} Stav;

typedef struct {
    struct termios povodne;
} Terminal;

typedef struct {
    int fd_na_server;
    int fd_zo_servera;
    pthread_mutex_t zamok;
    int bezi;
    Stav posledny;
    pthread_t vlakno_kresli;
} Klient;

void terminal_on(Terminal* t);
void terminal_off(Terminal* t);
void clear_screen(void);

int zapis_cely(int fd, const void* buf, size_t len);
int citaj_cely(int fd, void* buf, size_t len);

int skus_pripojit(int* fd_c2s, int* fd_s2c);
int spusti_server(void);

void vykresli(const Stav* s);

void nastav_stop(Klient* k);
void* posielaj(void* arg);
void* citaj_a_kresli(void* arg);

void flush_stdin(void);
void hraj(int fd_c2s, int fd_s2c, int nova, int sirka, int vyska);

#endif

