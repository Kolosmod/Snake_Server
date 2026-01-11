#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
#include <time.h>
#include <errno.h>

int zapis_cely(int fd, const void* buf, size_t len) {
    const char* p = (const char*)buf;
    size_t o = 0;
    while (o < len) {
        ssize_t n = write(fd, p + o, len - o);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        o += (size_t)n;
    }
    return 0;
}

int citaj_cely(int fd, void* buf, size_t len) {
    char* p = (char*)buf;
    size_t o = 0;
    while (o < len) {
        ssize_t n = read(fd, p + o, len - o);
        if (n == 0) return 0;
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        o += (size_t)n;
    }
    return 1;
}

int je_prekazka(const Hra* h, int x, int y) {
    for (int i = 0; i < h->pocet_prekazok; i++)
        if (h->prekazky[i].x == x && h->prekazky[i].y == y) return 1;
    return 0;
}

int je_na_tele(const Hadik* h, int x, int y) {
    for (int i = 0; i < h->dlzka; i++)
        if (h->telo[i].x == x && h->telo[i].y == y) return 1;
    return 0;
}

void nove_ovocie(Hra* h, Hadik* ha) {
    while (1) {
        int x = rand() % h->sirka;
        int y = rand() % h->vyska;
        if (x == ha->hlava.x && y == ha->hlava.y) continue;
        if (je_prekazka(h, x, y)) continue;
        if (je_na_tele(ha, x, y)) continue;
        ha->ovocie.x = x;
        ha->ovocie.y = y;
        return;
    }
}

void nastav(Hra* h, Hadik* ha, int s, int v) {
    if (s < 5) s = 5;
    if (v < 5) v = 5;

    h->sirka = s;
    h->vyska = v;
    h->koniec = 0;
    h->skore = 0;
    h->pauza = 0;

    ha->hlava.x = s / 2;
    ha->hlava.y = v / 2;
    ha->dlzka = 0;
    ha->smer = VPRAVO;

    ha->ovocie.x = 0;
    ha->ovocie.y = 0;
}

void generuj_prekazky(Hra* h) {
    h->pocet_prekazok = MAX_PREKAZOK;
    for (int i = 0; i < h->pocet_prekazok; i++) {
        h->prekazky[i].x = rand() % h->sirka;
        h->prekazky[i].y = rand() % h->vyska;
    }
}

void spracuj(Hra* h, Hadik* ha, char z) {
    if (z == 'p') h->pauza = !h->pauza;
    if (h->pauza) return;
    if (z == 'w' && ha->smer != DOLE) ha->smer = HORE;
    if (z == 's' && ha->smer != HORE) ha->smer = DOLE;
    if (z == 'a' && ha->smer != VPRAVO) ha->smer = VLAVO;
    if (z == 'd' && ha->smer != VLAVO) ha->smer = VPRAVO;
}

void logika(Hra* h, Hadik* ha) {
    if (h->pauza) return;

    for (int i = ha->dlzka - 1; i > 0; i--) ha->telo[i] = ha->telo[i - 1];
    if (ha->dlzka > 0) ha->telo[0] = ha->hlava;

    if (ha->smer == VLAVO) ha->hlava.x--;
    if (ha->smer == VPRAVO) ha->hlava.x++;
    if (ha->smer == HORE) ha->hlava.y--;
    if (ha->smer == DOLE) ha->hlava.y++;

    if (ha->hlava.x < 0 || ha->hlava.x >= h->sirka || ha->hlava.y < 0 || ha->hlava.y >= h->vyska)
        h->koniec = 1;

    if (je_prekazka(h, ha->hlava.x, ha->hlava.y)) h->koniec = 1;
    if (je_na_tele(ha, ha->hlava.x, ha->hlava.y)) h->koniec = 1;

    if (ha->hlava.x == ha->ovocie.x && ha->hlava.y == ha->ovocie.y) {
        h->skore += 10;
        if (ha->dlzka < MAX_TEL0) ha->dlzka++;
        nove_ovocie(h, ha);
    }
}

void nova_hra(Server* s, int w, int h) {
    nastav(&s->stav.hra, &s->stav.hadik, w, h);
    generuj_prekazky(&s->stav.hra);
    nove_ovocie(&s->stav.hra, &s->stav.hadik);
    s->stav.hra.pauza = 0;
    s->stav.hra.koniec = 0;
}

void* citaj(void* a) {
    Server* s = (Server*)a;

    while (1) {
        pthread_mutex_lock(&s->zamok);
        int bezi = s->bezi;
        pthread_mutex_unlock(&s->zamok);
        if (!bezi) break;

        char t;
        ssize_t n = read(s->fd_in, &t, 1);
        if (n < 0) { usleep(2000); continue; }
        if (n == 0) { usleep(2000); continue; }

        if (t == 'N') {
            int w, h;
            if (citaj_cely(s->fd_in, &w, sizeof(int)) <= 0) continue;
            if (citaj_cely(s->fd_in, &h, sizeof(int)) <= 0) continue;

            pthread_mutex_lock(&s->zamok);
            nova_hra(s, w, h);
            s->pripojeny = 1;
            pthread_mutex_unlock(&s->zamok);
        } else if (t == 'C') {
            pthread_mutex_lock(&s->zamok);
            s->pripojeny = 1;
            if (!s->stav.hra.koniec) s->stav.hra.pauza = 0;
            pthread_mutex_unlock(&s->zamok);
        } else if (t == 'D') {
            pthread_mutex_lock(&s->zamok);
            s->pripojeny = 0;
            if (!s->stav.hra.koniec) s->stav.hra.pauza = 1;
            pthread_mutex_unlock(&s->zamok);
        } else if (t == 'K') {
            char z;
            if (citaj_cely(s->fd_in, &z, 1) <= 0) continue;

            pthread_mutex_lock(&s->zamok);
            if (s->pripojeny && !s->stav.hra.koniec) spracuj(&s->stav.hra, &s->stav.hadik, z);
            pthread_mutex_unlock(&s->zamok);
        }
    }

    return NULL;
}

void* tik(void* a) {
    Server* s = (Server*)a;

    while (1) {
        pthread_mutex_lock(&s->zamok);
        int bezi = s->bezi;
        int pripojeny = s->pripojeny;

        if (!bezi) {
            pthread_mutex_unlock(&s->zamok);
            break;
        }

        if (pripojeny && !s->stav.hra.koniec) logika(&s->stav.hra, &s->stav.hadik);

        if (s->stav.hra.koniec) s->bezi = 0;

        Stav kopia = s->stav;
        pthread_mutex_unlock(&s->zamok);

        if (pripojeny) zapis_cely(s->fd_out, &kopia, sizeof(kopia));
        if (kopia.hra.koniec) break;

        sleep(1);
    }

    return NULL;
}

int main() {
    mkfifo(FIFO_C2S, 0666);
    mkfifo(FIFO_S2C, 0666);

    Server s;
    memset(&s, 0, sizeof(s));
    pthread_mutex_init(&s.zamok, NULL);
    s.bezi = 1;
    s.pripojeny = 0;

    srand((unsigned)time(NULL));
    nova_hra(&s, 20, 15);
    s.stav.hra.pauza = 1;

    s.fd_in = open(FIFO_C2S, O_RDWR | O_NONBLOCK);
    s.fd_out = open(FIFO_S2C, O_RDWR);

    pthread_t t1, t2;
    pthread_create(&t1, NULL, citaj, &s);
    pthread_create(&t2, NULL, tik, &s);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    close(s.fd_in);
    close(s.fd_out);
    pthread_mutex_destroy(&s.zamok);

    unlink(FIFO_C2S);
    unlink(FIFO_S2C);
    return 0;
}

