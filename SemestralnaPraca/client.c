#include "client.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <signal.h>
#include <string.h>
#include <errno.h>

void terminal_on(Terminal* t) {
    struct termios n;
    tcgetattr(STDIN_FILENO, &t->povodne);
    n = t->povodne;
    n.c_lflag &= ~(ICANON | ECHO);
    n.c_cc[VMIN] = 0;
    n.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &n);
}

void terminal_off(Terminal* t) {
    tcsetattr(STDIN_FILENO, TCSANOW, &t->povodne);
}

void clear_screen(void) {
    printf("\033[2J\033[H");
    fflush(stdout);
}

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

int skus_pripojit(int* fd_c2s, int* fd_s2c) {
    int a = open(FIFO_C2S, O_WRONLY | O_NONBLOCK);
    if (a < 0) return 0;

    int b = open(FIFO_S2C, O_RDONLY);
    if (b < 0) { close(a); return 0; }

    *fd_c2s = a;
    *fd_s2c = b;
    return 1;
}

int spusti_server(void) {
    pid_t pid = fork();
    if (pid == 0) {
        execl("./server", "server", NULL);
        _exit(1);
    }
    return pid > 0;
}

void vykresli(const Stav* s) {
    clear_screen();

    for (int i = 0; i < s->hra.sirka + 2; i++) printf("#");
    printf("\n");

    for (int y = 0; y < s->hra.vyska; y++) {
        for (int x = 0; x < s->hra.sirka; x++) {
            if (x == 0) printf("#");

            if (x == s->hadik.hlava.x && y == s->hadik.hlava.y) printf("O");
            else if (x == s->hadik.ovocie.x && y == s->hadik.ovocie.y) printf("F");
            else {
                int kresli = 0;

                for (int i = 0; i < s->hadik.dlzka; i++) {
                    if (s->hadik.telo[i].x == x && s->hadik.telo[i].y == y) {
                        printf("o");
                        kresli = 1;
                        break;
                    }
                }

                if (!kresli) {
                    int pre = 0;
                    for (int i = 0; i < s->hra.pocet_prekazok; i++) {
                        if (s->hra.prekazky[i].x == x && s->hra.prekazky[i].y == y) {
                            printf("X");
                            pre = 1;
                            break;
                        }
                    }
                    if (!pre) printf(" ");
                }
            }

            if (x == s->hra.sirka - 1) printf("#");
        }
        printf("\n");
    }

    for (int i = 0; i < s->hra.sirka + 2; i++) printf("#");
    printf("\nSkore: %d", s->hra.skore);
    if (s->hra.pauza) printf("  [PAUZA]");
    if (s->hra.koniec) printf("  [KONIEC]");
    printf("\n");
    fflush(stdout);
}

void nastav_stop(Klient* k) {
    pthread_mutex_lock(&k->zamok);
    k->bezi = 0;
    pthread_mutex_unlock(&k->zamok);
}

void* posielaj(void* arg) {
    Klient* k = (Klient*)arg;
    char z;

    while (1) {
        pthread_mutex_lock(&k->zamok);
        int bezi = k->bezi;
        pthread_mutex_unlock(&k->zamok);
        if (!bezi) break;

        if (read(STDIN_FILENO, &z, 1) > 0) {
            if (z == '\n') continue;

            if (z == 'x') {
                char typ = 'D';
                (void)zapis_cely(k->fd_na_server, &typ, 1);
                nastav_stop(k);
                pthread_cancel(k->vlakno_kresli);
                break;
            }

            if (z=='w' || z=='a' || z=='s' || z=='d' || z=='p') {
                char typ = 'K';
                (void)zapis_cely(k->fd_na_server, &typ, 1);
                (void)zapis_cely(k->fd_na_server, &z, 1);
            }
        }

        usleep(2000);
    }

    return NULL;
}

void* citaj_a_kresli(void* arg) {
    pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);

    Klient* k = (Klient*)arg;
    Stav s;

    while (1) {
        int r = citaj_cely(k->fd_zo_servera, &s, sizeof(s));
        if (r <= 0) break;

        pthread_mutex_lock(&k->zamok);
        k->posledny = s;
        int bezi = k->bezi;
        pthread_mutex_unlock(&k->zamok);

        if (!bezi) break;

        vykresli(&s);

        if (s.hra.koniec) {
            nastav_stop(k);
            break;
        }
    }

    return NULL;
}

void flush_stdin(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

void hraj(int fd_c2s, int fd_s2c, int nova, int sirka, int vyska) {
    Klient k;
    memset(&k, 0, sizeof(k));
    pthread_mutex_init(&k.zamok, NULL);

    k.bezi = 1;
    k.fd_na_server = fd_c2s;
    k.fd_zo_servera = fd_s2c;

    if (nova) {
        char typ = 'N';
        (void)zapis_cely(k.fd_na_server, &typ, 1);
        (void)zapis_cely(k.fd_na_server, &sirka, sizeof(int));
        (void)zapis_cely(k.fd_na_server, &vyska, sizeof(int));
    } else {
        char typ = 'C';
        (void)zapis_cely(k.fd_na_server, &typ, 1);
    }

    Terminal t;
    terminal_on(&t);

    pthread_t t_posli;
    pthread_create(&k.vlakno_kresli, NULL, citaj_a_kresli, &k);
    pthread_create(&t_posli, NULL, posielaj, &k);

    pthread_join(t_posli, NULL);
    pthread_join(k.vlakno_kresli, NULL);

    terminal_off(&t);
    clear_screen();

    close(k.fd_na_server);
    close(k.fd_zo_servera);

    pthread_mutex_destroy(&k.zamok);
}

int main() {
    signal(SIGCHLD, SIG_IGN);

    while (1) {
        printf("\n1) Nova hra\n2) Pripojit\n0) Koniec\nVyber: ");
        int v;
        if (scanf("%d", &v) != 1) return 0;
        flush_stdin();

        if (v == 0) break;

        if (v == 1) {
            int w, h;
            printf("Sirka: ");
            scanf("%d", &w);
            printf("Vyska: ");
            scanf("%d", &h);
            flush_stdin();

            int a, b;
            if (!skus_pripojit(&a, &b)) {
                if (!spusti_server()) continue;

                int ok = 0;
                for (int i = 0; i < 50; i++) {
                    usleep(100000);
                    if (skus_pripojit(&a, &b)) { ok = 1; break; }
                }
                if (!ok) continue;
            }

            hraj(a, b, 1, w, h);
            continue;
        }

        if (v == 2) {
            int a, b;
            if (!skus_pripojit(&a, &b)) {
                printf("Server nebezi\n");
                continue;
            }
            hraj(a, b, 0, 0, 0);
            continue;
        }
    }

    return 0;
}

