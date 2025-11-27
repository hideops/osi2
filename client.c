#include <stdbool.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <string.h>
#include <sys/stat.h>

struct shared_memory {
    char text[4096];
    bool server_stopped;
    bool client_stopped;
};

void find_numbers_sum(const char *input, char *result) {
    float total = 0.0f;
    const char *current = input;
    while (*current != '\0') {
        while (*current == ' ' || *current == '\t' || *current == '\n') {
            current++;
        }
        int multiplier = 1;
        if (*current == '-') {
            multiplier = -1;
            current++;
        }
        float number = 0.0f;
        float fraction_weight = 0.1f;
        int has_number = 0;
        while (*current >= '0' && *current <= '9') {
            number = number * 10 + (*current - '0');
            current++;
            has_number = 1;
        }
        if (*current == '.') {
            current++;
            while (*current >= '0' && *current <= '9') {
                number += (*current - '0') * fraction_weight;
                fraction_weight *= 0.1f;
                current++;
                has_number = 1;
            }
        }

        if (has_number) {
            total += number * multiplier;
        }
        while (*current != '\0' && *current != ' ' && *current != '\t' && *current != '\n') {
            current++;
        }
    }
    int result_index = 0;
    int integer_part = (int)total;
    float decimal_part = total - integer_part;
    if (decimal_part < 0) decimal_part = -decimal_part;
    char digits_buffer[32];
    int digits_count = 0;
    int absolute_value = integer_part < 0 ? -integer_part : integer_part;
    while (absolute_value > 0) {
      digits_buffer[digits_count] = '0' + (absolute_value % 10);
      digits_count++;
      absolute_value = absolute_value / 10;
    }
    if (integer_part < 0) {
        result[result_index++] = '-';
    }
    while (digits_count > 0) {
        result[result_index++] = digits_buffer[--digits_count];
    }

    result[result_index++] = '.';
    for (int count = 0; count < 2; count++) {
        decimal_part *= 10;
        int digit = (int)decimal_part;
        result[result_index++] = '0' + digit;
        decimal_part -= digit;
    }
    result[result_index++] = '\n';
    result[result_index] = '\0';
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        const char error_msg[] = "Usage: client <parent_pid>\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    
    int parent_pid = atoi(argv[1]);
    char memory_name[32];
    char server_sem_name[32];
    char client_sem_name[32];
    snprintf(memory_name, sizeof(memory_name), "/lab_shm_%d", parent_pid);
    snprintf(server_sem_name, sizeof(server_sem_name), "/sem_parent_%d", parent_pid);
    snprintf(client_sem_name, sizeof(client_sem_name), "/sem_child_%d", parent_pid);
    int memory_fd = shm_open(memory_name, O_RDWR, 0666);
    if (memory_fd == -1) {
        const char error_msg[] = "Error opening shared memory\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    struct shared_memory *shared = mmap(NULL, sizeof(struct shared_memory), PROT_READ | PROT_WRITE, MAP_SHARED, memory_fd, 0);
    if (shared == MAP_FAILED) {
        const char error_msg[] = "Error mapping shared memory\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }

    sem_t *server_semaphore = sem_open(server_sem_name, 0);
    sem_t *client_semaphore = sem_open(client_sem_name, 0);
    if (server_semaphore == SEM_FAILED || client_semaphore == SEM_FAILED) {
        const char error_msg[] = "Error opening semaphores\n";
        write(STDERR_FILENO, error_msg, sizeof(error_msg) - 1);
        exit(EXIT_FAILURE);
    }
    char output_buffer[64];
    int continue_working = 1;
    while (continue_working) {
        sem_wait(client_semaphore);
        if (shared->server_stopped) {
            sem_post(server_semaphore);
            break;

        if (shared->client_stopped) {
            sem_post(server_semaphore);
            break;
        }  
        find_numbers_sum(shared->text, output_buffer);
        write(STDOUT_FILENO, output_buffer, strlen(output_buffer));
        
        sem_post(server_semaphore);
    }
    munmap(shared, sizeof(struct shared_memory));
    close(memory_fd);
    sem_close(server_semaphore);
    sem_close(client_semaphore);
    return 0;
}
