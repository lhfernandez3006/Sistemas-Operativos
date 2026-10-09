/* Fig. 3 - Algoritmo de Peterson (2 hilos). Se usan barreras de memoria,
   como advierte la guía, para que funcione en CPUs modernas. */
#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>

volatile bool flag[2] = {false, false};
volatile int turn;

int contador = 0;
void *proceso(void *arg) {
    int i = *(int *)arg, j = 1 - i;
    for (int k = 0; k < 100000; k++) {
        flag[i] = true;
        turn = j;
        __sync_synchronize();                 /* barrera de memoria */
        while (flag[j] && turn == j) { }      /* espera activa */
        contador++;                           /* sección crítica */
        flag[i] = false;
    }
    return NULL;
}

int main() {
    pthread_t t0, t1; int id0 = 0, id1 = 1;
    pthread_create(&t0, NULL, proceso, &id0);
    pthread_create(&t1, NULL, proceso, &id1);
    pthread_join(t0, NULL); pthread_join(t1, NULL);
    
    printf("Contador final (Peterson): %d (esperado 200000)\n", contador);
    return 0;
}