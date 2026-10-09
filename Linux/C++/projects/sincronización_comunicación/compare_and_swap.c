/* Figs. 6 y 7 - Candado con Compare-and-Swap (atómico real de GCC) */
#include <stdio.h>
#include <pthread.h>

static int lock = 0;   /* 0 = libre, 1 = ocupado */
static int compare_and_swap(int *value, int expected, int new_value) {
    __atomic_compare_exchange_n(value, &expected, new_value, 0,
                                __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;   /* valor original */
}

int contador = 0;
void *proceso(void *arg) {
    for (int i = 0; i < 100000; i++) {
        while (compare_and_swap(&lock, 0, 1) != 0) { }
        contador++;
        __atomic_store_n(&lock, 0, __ATOMIC_SEQ_CST);
    }
    return NULL;
}

int main() {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, proceso, NULL);
    pthread_create(&t2, NULL, proceso, NULL);
    pthread_join(t1, NULL); pthread_join(t2, NULL);
    
    printf("Contador final (CAS): %d (esperado 200000)\n", contador);
    return 0;
}