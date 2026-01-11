#ifndef SERVER_H
#define SERVER_H

#include <pthread.h>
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
    int fd_in;
    int fd_out;
    pthread_mutex_t zamok;
    int bezi;
    int pripojeny;
    Stav stav;
} Server;

int zapis_cely(int fd, const void* buf, size_t len);
int citaj_cely(int fd, void* buf, size_t len);

int je_prekazka(const Hra* h, int x, int y);
int je_na_tele(const Hadik* h, int x, int y);

void nove_ovocie(Hra* h, Hadik* ha);
void nastav(Hra* h, Hadik* ha, int s, int v);
void generuj_prekazky(Hra* h);

void spracuj(Hra* h, Hadik* ha, char z);
void logika(Hra* h, Hadik* ha);

void nova_hra(Server* s, int w, int h);

void* citaj(void* a);
void* tik(void* a);

#endif

