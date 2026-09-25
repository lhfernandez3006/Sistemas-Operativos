#include <iostream>
#include <vector>
#include <queue>
#include <algorithm>
#include <iomanip>
#include <string>
#include <climits>

using namespace std;

// Estructura para representar un proceso
struct  Process {
    int id;
    int arrival;
    int burst;
    int priority;
    int remaining;  //Tiempo de CPU restante
    int completion;
    int waiting;
    int turnaround;
};

//Función de reinicio
void resetProcesses(vector<Process>& processes) {
    for (auto& process : processes) {
        process.remaining = process.burst;
        process.completion = 0;
        process.waiting = 0;
        process.turnaround = 0;
    }
}

//Impime los resultados de los procesos
void imprimirTabla(const string& nombreAlgoritmo,
                   const vector<Process>& processes) {

    double sumaEspera = 0;
    double sumaRetorno = 0;

    // Encabezado del algoritmo
    cout << "\n";
    cout << "============================================================\n";
    cout << "                 ALGORITMO: "
         << nombreAlgoritmo << "\n";
    cout << "============================================================\n";
    cout << "\n";

    // Encabezado de la tabla
    cout << left
         << setw(6)  << "ID"
         << setw(10) << "Llegada"
         << setw(10) << "Rafaga"
         << setw(12) << "Prioridad"
         << setw(13) << "Completado"
         << setw(10) << "Espera"
         << setw(10) << "Retorno"
         << endl;

    cout << string(71, '-') << endl;

    // Datos de los procesos
    for (const auto& process : processes) {

        cout << left
             << setw(6)  << process.id
             << setw(10) << process.arrival
             << setw(10) << process.burst
             << setw(12) << process.priority
             << setw(13) << process.completion
             << setw(10) << process.waiting
             << setw(10) << process.turnaround
             << endl;

        sumaEspera += process.waiting;
        sumaRetorno += process.turnaround;
    }

    cout << "\n";

    cout << fixed << setprecision(2);

    cout << "Promedio de tiempo de espera: "
         << sumaEspera / processes.size()
         << endl;

    cout << "Promedio de tiempo de retorno: "
         << sumaRetorno / processes.size()
         << endl;

    cout << "\n";
}

//Implementar FCFS
vector<Process> simularFCFS(vector<Process> processes) {
    resetProcesses(processes);
    sort(processes.begin(), processes.end(), [](const Process& a, const Process& b) { return a.arrival < b.arrival; });
    
    int tiempoActual = 0;
    for (auto& process : processes) {
        if (tiempoActual < process.arrival) tiempoActual = process.arrival;
        process.waiting = tiempoActual - process.arrival;
        tiempoActual += process.burst;
        process.completion = tiempoActual;
        process.turnaround = process.completion - process.arrival;
    }

    //Se ordena por ID para que la tabla sea comparable con las demás
    sort(processes.begin(), processes.end(),
     [](const Process& a, const Process& b) { return a.id < b.id; });
    return processes;
}

//Implementar SJF
vector<Process> simularSJF(vector<Process> processes) {
    resetProcesses(processes);
    int n = processes.size();
    vector<bool> terminado(n, false);
    int tiempoActual = 0, completados = 0;

    while (completados < n) {
        int idxElegido = -1;
        int menorRafaga = INT_MAX;

        for (int i = 0; i < n; i++) {
            if (!terminado[i] && processes[i].arrival <= tiempoActual) {
                if (processes[i].burst < menorRafaga) {
                    menorRafaga = processes[i].burst;
                    idxElegido = i;
                }
            }
        }

        if (idxElegido == -1) {
            //No hay procesos listos, avanzar el tiempo
            tiempoActual++;
            continue;
        }

        Process& procesoElegido = processes[idxElegido];
        procesoElegido.waiting = tiempoActual - procesoElegido.arrival;
        tiempoActual += procesoElegido.burst;
        procesoElegido.completion = tiempoActual;
        procesoElegido.turnaround = procesoElegido.completion - procesoElegido.arrival;
        terminado[idxElegido] = true;
        completados++;
    }

sort(processes.begin(), processes.end(),
     [](const Process& a, const Process& b) { return a.id < b.id; });
    return processes;
}

//Implementar Prioridades
vector<Process> simularPrioridades(vector<Process> processes) {
    resetProcesses(processes);
    int n = processes.size();
    vector<bool> terminado(n, false);
    int tiempoActual = 0, completados = 0;

    while (completados < n) {
        int idxElegido = -1;
        int mayorPrioridad = INT_MAX;

        for (int i = 0; i < n; i++) {
            if (!terminado[i] && processes[i].arrival <= tiempoActual) {
                if (processes[i].priority < mayorPrioridad) {
                    mayorPrioridad = processes[i].priority;
                    idxElegido = i;
                }
            }
        }

        if (idxElegido == -1) {
            tiempoActual++;
            continue;
        }

        Process& procesoElegido = processes[idxElegido];
        procesoElegido.waiting = tiempoActual - procesoElegido.arrival;
        tiempoActual += procesoElegido.burst;
        procesoElegido.completion = tiempoActual;
        procesoElegido.turnaround = procesoElegido.completion - procesoElegido.arrival;
        terminado[idxElegido] = true;
        completados++;
    }

    sort(processes.begin(), processes.end(),
     [](const Process& a, const Process& b) { return a.id < b.id; });
    return processes;
}

// Implementar Round Robin
vector<Process> simularRoundRobin(vector<Process> processes, int quantum) {
    resetProcesses(processes);
    int n = processes.size();

    sort(processes.begin(), processes.end(),
         [](const Process& a, const Process& b) { return a.arrival < b.arrival; });

    queue<int> colaListos;
    vector<bool> enCola(n, false);
    int tiempoActual = 0, completados = 0, siguienteLlegada = 0;

    // Se agrega el primer proceso dispuesto a la cola
    if (n > 0) {
        tiempoActual = processes[0].arrival;
    }

    auto encolarLlegadas = [&]() {
        while (siguienteLlegada < n &&
               processes[siguienteLlegada].arrival <= tiempoActual) {
            colaListos.push(siguienteLlegada);
            enCola[siguienteLlegada] = true;
            siguienteLlegada++;
        }
    };

    encolarLlegadas();

    while (completados < n) {

        if (colaListos.empty()) {
            // Avanza el tiempo hasta la próxima llegada
            tiempoActual = processes[siguienteLlegada].arrival;
            encolarLlegadas();
        }

        int idx = colaListos.front();
        colaListos.pop();
        Process& procesoActual = processes[idx];

        int ejecucion = min(quantum, procesoActual.remaining);
        tiempoActual += ejecucion;
        procesoActual.remaining -= ejecucion;

        // Agregar los procesos que llegaron durante la ejecución
        encolarLlegadas();

        if (procesoActual.remaining > 0) {
            colaListos.push(idx);
        } else {
            procesoActual.completion = tiempoActual;
            procesoActual.turnaround = procesoActual.completion - procesoActual.arrival;
            procesoActual.waiting = procesoActual.turnaround - procesoActual.burst;
            completados++;
        }
    }

    // Ordenar por ID para mostrar la tabla de forma consistente
    sort(processes.begin(), processes.end(),
         [](const Process& a, const Process& b) {return a.id < b.id;});
    return processes;
}

//Funcion principal
int main() {
    vector<Process> processes = {
        {1, 0, 8, 3, 0, 0, 0, 0},
        {2, 1, 4, 1, 0, 0, 0, 0},
        {3, 2, 9, 3, 0, 0, 0, 0},
        {4, 3, 5, 2, 0, 0, 0, 0},
        {5, 4, 2, 5, 0, 0, 0, 0}
    };

    int quantum = 3; // Quantum para Round Robin

    cout << "=================================================================\n";
    cout << " SIMULADOR COMPARATIVO DE ALGORITMOS DE PLANIFICACION DE CPU\n";
    cout << " Procesos de entrada: " << processes.size()
         << "   |   Quantum (RR): " << quantum << "\n";
    cout << "=================================================================\n";

    auto resultadosFCFS = simularFCFS(processes);
    auto resultadosSJF = simularSJF(processes);
    auto resultadosPrioridades = simularPrioridades(processes);
    auto resultadosRoundRobin = simularRoundRobin(processes, quantum);

    imprimirTabla("FCFS (First-Come, First-Served)", resultadosFCFS);

    imprimirTabla("SJF (Shortest Job First)", resultadosSJF);

    imprimirTabla("Prioridades (no apropiativo)", resultadosPrioridades);

    imprimirTabla("Round Robin (Quantum = " + to_string(quantum) + ")", resultadosRoundRobin);

    //Tabla resumen comparativa

    auto promedio = [](const vector<Process>& v, bool espera){
        double suma = 0;
        for (const auto& p : v) {
            suma += espera ? p.waiting : p.turnaround;
        }
        return suma / v.size();
    };

    cout << "\n\n============ RESUMEN COMPARATIVO ============\n";
    cout << left << setw(28) << "Algoritmo"
         << setw(18) << "Espera promedio"
         << setw(18) << "Retorno promedio" << "\n";
    cout << fixed << setprecision(2);
    cout << left << setw(28) << "FCFS"
         << setw(18) << promedio(resultadosFCFS, true)
         << setw(18) << promedio(resultadosFCFS, false) << "\n";
    cout << left << setw(28) << "SJF"
         << setw(18) << promedio(resultadosSJF, true)
         << setw(18) << promedio(resultadosSJF, false) << "\n";
    cout << left << setw(28) << "Prioridades"
         << setw(18) << promedio(resultadosPrioridades, true)
         << setw(18) << promedio(resultadosPrioridades, false) << "\n";
    cout << left << setw(28) << ("Round Robin (q=" + to_string(quantum) + ")")
         << setw(18) << promedio(resultadosRoundRobin, true)
         << setw(18) << promedio(resultadosRoundRobin, false) << "\n";

    cout << "\nSugerencia: modifique 'procesosBase' o 'quantum' y vuelva a\n"
         << "compilar/ejecutar para explorar cómo cambian los promedios.\n";

    return 0;
    
}
