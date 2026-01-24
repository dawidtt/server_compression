#include <stdio.h>
#include <sys/socket.h>
#include <string.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <signal.h>
#include <sys/stat.h>

#define PORT 8080
#define BUF_SIZE 4096

void handle_compression(int client_fd) {

    // Tworzenie unikalnego katalogu tymczasowego (PID procesu)
    char dir_name[64];
    sprintf(dir_name, "tmp_%d", getpid());
    mkdir(dir_name, 0777);


    // Odbiór liczby plików (4 bajty, kolejność sieciowa)
    uint32_t num_files_net, num_files;
    if (read(client_fd, &num_files_net, 4) <= 0) return;
    num_files = ntohl(num_files_net);


    // Pętla odbierająca kolejne pliki
    for (uint32_t i = 0; i < num_files; i++) {
        uint32_t name_len, file_size;
        
        //  Nazwa pliku
        read(client_fd, &name_len, 4);
        name_len = ntohl(name_len);
        char filename[256] = {0};
        read(client_fd, filename, name_len);
        
        // Rozmiar danych
        read(client_fd, &file_size, 4);
        file_size = ntohl(file_size);
        
        // Utworzenie pełnej ścieżki do pliku
        char filepath[512];
        sprintf(filepath, "%s/%s", dir_name, filename);
        
         // Odbiór zawartości pliku blokami
        FILE *fp = fopen(filepath, "wb");
        char buffer[BUF_SIZE];
        uint32_t received = 0;
        while (received < file_size) {
            int to_read = (file_size - received < BUF_SIZE) ? (file_size - received) : BUF_SIZE;
            int n = read(client_fd, buffer, to_read);
            if (n <= 0) break;
            fwrite(buffer, 1, n, fp);
            received += n;
        }
        fclose(fp);
    }

    // Kompresja plików 
    char arch_name[128], cmd[512];
    sprintf(arch_name, "res_%d.tar.gz", getpid());
    sprintf(cmd, "tar -czf %s -C %s .", arch_name, dir_name);
    system(cmd);

    // Ustalenie rozmiaru archiwum
    FILE *afp = fopen(arch_name, "rb");
    fseek(afp, 0, SEEK_END);
    uint32_t arch_size = ftell(afp);
    fseek(afp, 0, SEEK_SET);

     // Wysłanie rozmiaru archiwum do klienta
    uint32_t arch_size_net = htonl(arch_size);
    write(client_fd, &arch_size_net, 4);

    // Wysyłanie zawartości archiwum blokami
    char buffer[BUF_SIZE];
    int n;
    while ((n = fread(buffer, 1, BUF_SIZE, afp)) > 0) {
        write(client_fd, buffer, n);
    }
    fclose(afp);

    sprintf(cmd, "rm -rf %s %s", dir_name, arch_name);
    system(cmd);
}

int main() {
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t size_len;

    signal(SIGCHLD, SIG_IGN); //  zapobiega zombie

    server_fd = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    
    // Ustawienie opcji SO_REUSEADDR (szybki restart serwera)
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    bind(server_fd, (struct sockaddr*) &server_addr, sizeof(server_addr));
    listen(server_fd, 10);

    printf("Serwer kompresji uruchomiony na porcie %d...\n", PORT);

    while(1) {
        size_len = sizeof(client_addr);
        client_fd = accept(server_fd, (struct sockaddr*) &client_addr, &size_len);

        if(!fork()) {
            close(server_fd);
            printf("Klient connected: %s\n", inet_ntoa(client_addr.sin_addr));
            handle_compression(client_fd);
            close(client_fd);
            exit(0);
        }
        close(client_fd);
    }
    return 0;
}