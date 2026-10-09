/* Figs. 4 y 5 - Candado con Test-and-Set (instrucción atómica real de GCC) */
#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>

static bool lock = false;
static bool test_and_set(bool *target) {
    return __atomic_test_and_set(target, __ATOMIC_SEQ_CST);
}

int contador = 0;
void *proceso(void *arg) {
    for (int i = 0; i < 100000; i++) {
        while (test_and_set(&lock)) { }       /* espera activa */
        contador++;                           /* sección crítica */
        __atomic_clear(&lock, __ATOMIC_SEQ_CST); /* lock = false */
    }
    return NULL;
}

int main() {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, proceso, NULL);
    pthread_create(&t2, NULL, proceso, NULL);
    pthread_join(t1, NULL); pthread_join(t2, NULL);
    
    printf("Contador final (TAS): %d (esperado 200000)\n", contador);
    return 0;
}