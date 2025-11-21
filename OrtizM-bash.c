#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>      // Para open, O_CREAT, etc.
#include <sys/stat.h>   // Para permisos de archivos
#include <dirent.h>     // Para leer directorios (ls)

#define MAX_CMD 1024
#define MAX_ARGS 64

// --- FUNCIONES DE COMANDOS INTEGRADOS (Built-ins) ---

// Implementación de 'ls' usando system calls (opendir, readdir)
void mi_ls() {
    DIR *d;
    struct dirent *dir;
    d = opendir("."); // Abre directorio actual
    if (d) {
        while ((dir = readdir(d)) != NULL) {
            // Imprime el nombre del archivo
            if (dir->d_name[0] != '.') { // Ocultar archivos que empiezan con punto
                printf("%s  ", dir->d_name);
            }
        }
        printf("\n");
        closedir(d);
    } else {
        perror("Error en ls");
    }
}

// Implementación de 'cp' (copiar) byte a byte
void mi_cp(char *origen, char *destino) {
    char buffer[1024];
    int fd_origen = open(origen, O_RDONLY);
    // 0644 da permisos de lectura/escritura al dueño
    int fd_destino = open(destino, O_CREAT | O_WRONLY | O_TRUNC, 0644);

    if (fd_origen == -1 || fd_destino == -1) {
        perror("Error al abrir archivos para cp");
        return;
    }

    int leidos;
    // Leemos del origen y escribimos en el destino
    while ((leidos = read(fd_origen, buffer, sizeof(buffer))) > 0) {
        write(fd_destino, buffer, leidos);
    }

    close(fd_origen);
    close(fd_destino);
}

// Implementación de 'cat' (mostrar contenido)
void mi_cat(char *archivo) {
    char buffer[1024];
    int fd = open(archivo, O_RDONLY);
    if (fd == -1) {
        perror("Error abriendo archivo");
        return;
    }
    
    int leidos;
    while ((leidos = read(fd, buffer, sizeof(buffer))) > 0) {
        write(STDOUT_FILENO, buffer, leidos); // Escribe en pantalla
    }
    printf("\n");
    close(fd);
}

// --- MAIN ---

int main() {
    char linea[MAX_CMD];
    char *args[MAX_ARGS];
    
    while (1) {
        // 1. Prompt interactivo
        printf("epn_shell$ ");
        fflush(stdout);

        // 2. Leer entrada
        if (fgets(linea, MAX_CMD, stdin) == NULL) break; // Salir con Ctrl+D

        // Quitar el salto de línea al final que deja fgets
        linea[strcspn(linea, "\n")] = 0;
        if (strlen(linea) == 0) continue;

        // 3. Separar argumentos (Parsing simple)
        int i = 0;
        char *token = strtok(linea, " ");
        while (token != NULL) {
            args[i] = token;
            i++;
            token = strtok(NULL, " ");
        }
        args[i] = NULL; // El último argumento siempre debe ser NULL para execvp

        if (args[0] == NULL) continue;

        // 4. Detectar Background (&) usando un ciclo FOR
        int background = 0;
        int total_args = i;
        // Revisamos el último argumento
        if (total_args > 0 && strcmp(args[total_args - 1], "&") == 0) {
            background = 1;
            args[total_args - 1] = NULL; // Quitamos el & para que no estorbe al comando
        }

        // 5. Identificar qué comando es (Built-ins o Externo)
        
        if (strcmp(args[0], "exit") == 0) {
            break; // Salir del shell
        } 
        else if (strcmp(args[0], "cd") == 0) {
            if (args[1] == NULL) fprintf(stderr, "Error: falta directorio\n");
            else chdir(args[1]); // System call para cambiar directorio
        } 
        else if (strcmp(args[0], "pwd") == 0) {
            char cwd[1024];
            getcwd(cwd, sizeof(cwd)); // System call para obtener ruta actual
            printf("%s\n", cwd);
        } 
        else if (strcmp(args[0], "ls") == 0) {
            mi_ls();
        } 
        else if (strcmp(args[0], "mkdir") == 0) {
            if (args[1]) mkdir(args[1], 0755); // System call para crear carpeta
        } 
        else if (strcmp(args[0], "rm") == 0) {
            if (args[1]) unlink(args[1]); // System call para borrar archivo
        } 
        else if (strcmp(args[0], "mv") == 0) {
            if (args[1] && args[2]) rename(args[1], args[2]); // System call para mover
        } 
        else if (strcmp(args[0], "cp") == 0) {
            if (args[1] && args[2]) mi_cp(args[1], args[2]);
        } 
        else if (strcmp(args[0], "cat") == 0) {
            if (args[1]) mi_cat(args[1]);
        } 
        else {
            // --- COMANDOS EXTERNOS (fork + exec) ---
            pid_t pid = fork();

            if (pid == 0) {
                // === PROCESO HIJO ===
                
                // Bucle FOR para buscar redirecciones antes de ejecutar
                for (int j = 0; args[j] != NULL; j++) {
                    
                    // Redirección de salida (>)
                    if (strcmp(args[j], ">") == 0) {
                        char *archivo_salida = args[j+1];
                        int fd = open(archivo_salida, O_CREAT | O_WRONLY | O_TRUNC, 0644);
                        dup2(fd, STDOUT_FILENO); // La salida estándar ahora es el archivo
                        close(fd);
                        args[j] = NULL; // Cortamos el comando aquí para que execvp no lea el '>'
                    }
                    
                    // Redirección de entrada (<)
                    if (strcmp(args[j], "<") == 0) {
                        char *archivo_entrada = args[j+1];
                        int fd = open(archivo_entrada, O_RDONLY);
                        dup2(fd, STDIN_FILENO); // La entrada estándar ahora es el archivo
                        close(fd);
                        args[j] = NULL; 
                    }
                }

                // Ejecutar el comando (ej: vim, gcc, top)
                execvp(args[0], args);
                
                // Si execvp falla, imprime error y mata al hijo
                perror("Comando desconocido");
                exit(1); 
            } else {
                // === PROCESO PADRE ===
                if (background == 1) {
                    printf("[Ejecutando en background PID: %d]\n", pid);
                } else {
                    wait(NULL); // Esperamos a que el hijo termine
                }
            }
        }
    }
    return 0;
}
