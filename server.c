#include <stdbool.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>

struct shared_memory {
    char text[4096];
    bool server_done;
    bool client_done;
};

int main() {
    char input_filename[256];
    const char message[] = "Введите имя файла: ";
    write(STDOUT_FILENO, message, sizeof(message) - 1);
    ssize_t filename_length = read(STDIN_FILENO, input_filename, sizeof(input_filename) - 1);
    if (filename_length <= 0) {
        const char error_msg[] = "Ошибка ввода имени файла\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    if (input_filename[filename_length - 1] == '\n')
        input_filename[filename_length - 1] = '\0';
    else
        input_filename[filename_length] = '\0';
    int file_descriptor = open(input_filename, O_RDONLY);
    if (file_descriptor == -1) {
        const char error_msg[] = "Ошибка открытия файла\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    int server_pid = getpid();
    char memory_name[32];
    char server_sem_name[32];
    char client_sem_name[32]
    snprintf(memory_name, sizeof(memory_name), "/lab_shm_%d", server_pid);
    snprintf(server_sem_name, sizeof(server_sem_name), "/sem_parent_%d", server_pid);
    snprintf(client_sem_name, sizeof(client_sem_name), "/sem_child_%d", server_pid);
    int memory_fd = shm_open(memory_name, O_CREAT | O_RDWR, 0666);
    if (memory_fd == -1) {
        const char error_msg[] = "Ошибка создания shared memory\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    if (ftruncate(memory_fd, sizeof(struct shared_memory)) == -1) {
        const char error_msg[] = "Ошибка установки размера shared memory\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    struct shared_memory *shared = mmap(NULL, sizeof(struct shared_memory), PROT_READ | PROT_WRITE, MAP_SHARED, memory_fd, 0);
    if (shared == MAP_FAILED) {
        const char error_msg[] = "Ошибка mmap\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    shared->server_done = false;
    shared->client_done = false;
    sem_t *server_sem = sem_open(server_sem_name, O_CREAT, 0666, 1);
    sem_t *client_sem = sem_open(client_sem_name, O_CREAT, 0666, 0);
    if (server_sem == SEM_FAILED || client_sem == SEM_FAILED) {
        const char error_msg[] = "Ошибка создания семафоров\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    pid_t child_pid = fork();
    if (child_pid == -1) {
        const char error_msg[] = "Ошибка fork()\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }

    if (child_pid == 0) {
        close(file_descriptor)
        char pid_string[16];
        snprintf(pid_string, sizeof(pid_string), "%d", server_pid);
        execl("./client", "client", pid_string, NULL);
        const char error_msg[] = "Ошибка execl()\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    } else {
        close(file_descriptor);
        ssize_t read_bytes;
        bool has_more_data = true
        while (has_more_data && !shared->client_done) {
            sem_wait(server_sem);
            if (shared->client_done) {
                sem_post(client_sem);
                break;
            }
            
            read_bytes = read(file_descriptor, shared->text, 4095);
            if (read_bytes <= 0) {
                shared->server_done = true;
                has_more_data = false;
            } else {
                shared->text[read_bytes] = '\0';
            }
            sem_post(client_sem)
            if (has_more_data && !shared->client_done) {
                sem_wait(server_sem);
            }
        }
        close(file_descriptor);
        wait(NULL);
    }
    munmap(shared, sizeof(struct shared_memory));
    close(memory_fd);
    shm_unlink(memory_name);
    sem_close(server_sem);
    sem_close(client_sem);
    sem_unlink(server_sem_name);
    sem_unlink(client_sem_name);
    return 0;
}
