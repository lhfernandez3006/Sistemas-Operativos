/* Fig. 1 - Condición de carrera: contador++ sin sincronización */
#include <stdio.h>
#include <pthread.h>

int contador = 0;
void *incrementar(void *arg) {
    for (int i = 0; i < 5000000; i++) contador++;   /* NO atómico */
    return NULL;
}

int main() {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, incrementar, NULL);
    pthread_create(&t2, NULL, incrementar, NULL);
    pthread_join(t1, NULL); pthread_join(t2, NULL);
    
    printf("Contador final: %d (esperado 10000000)\n", contador);
    return 0;
}