#define _GNU_SOURCE
#include "rpc_utils.h"
#include <dlfcn.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <stdarg.h>

// Global state
static char g_rpc_error[MAX_ERROR_LENGTH] = {0};
static int g_log_level = 1; // Default to WARN
static bool g_thrift_initialized = false;
static bool g_protobuf_initialized = false;
static pthread_mutex_t g_rpc_mutex = PTHREAD_MUTEX_INITIALIZER;

// Helper functions
static void set_error(const char* message) {
    pthread_mutex_lock(&g_rpc_mutex);
    snprintf(g_rpc_error, sizeof(g_rpc_error), "%s", message);
    pthread_mutex_unlock(&g_rpc_mutex);
}

static void log_message(int level, const char* format, ...) {
    if (level > g_log_level) return;
    
    const char* level_str[] = {"ERROR", "WARN", "INFO", "DEBUG"};
    printf("[RPC-%s] ", level_str[level]);
    
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
}

// RPC Client implementation
struct RPCClient {
    RPCClientConfig config;
    int socket_fd;
    bool is_connected;
    pthread_mutex_t mutex;
    void* protocol_context; // Protocol-specific context
    uint64_t request_count;
    double total_response_time;
};

RPCClient* rpc_client_create(const RPCClientConfig* config) {
    if (!config) {
        set_error("Invalid client configuration");
        return NULL;
    }
    
    RPCClient* client = calloc(1, sizeof(RPCClient));
    if (!client) {
        set_error("Memory allocation failed");
        return NULL;
    }
    
    memcpy(&client->config, config, sizeof(RPCClientConfig));
    client->socket_fd = -1;
    client->is_connected = false;
    pthread_mutex_init(&client->mutex, NULL);
    
    log_message(2, "Created RPC client for endpoint: %s", config->endpoint);
    return client;
}

void rpc_client_destroy(RPCClient* client) {
    if (!client) return;
    
    if (client->is_connected) {
        rpc_client_disconnect(client);
    }
    
    pthread_mutex_destroy(&client->mutex);
    free(client);
    log_message(2, "Destroyed RPC client");
}

bool rpc_client_connect(RPCClient* client) {
    if (!client) {
        set_error("Invalid client");
        return false;
    }
    
    pthread_mutex_lock(&client->mutex);
    
    if (client->is_connected) {
        pthread_mutex_unlock(&client->mutex);
        return true;
    }
    
    // Parse endpoint (assuming format: protocol://host:port)
    char protocol[32], host[256];
    int port;
    
    if (sscanf(client->config.endpoint, "%31[^:]://%255[^:]:%d", protocol, host, &port) != 3) {
        pthread_mutex_unlock(&client->mutex);
        set_error("Invalid endpoint format");
        return false;
    }
    
    // Create socket based on transport
    if (client->config.transport == RPC_TRANSPORT_TCP) {
        client->socket_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (client->socket_fd < 0) {
            pthread_mutex_unlock(&client->mutex);
            set_error("Failed to create TCP socket");
            return false;
        }
        
        struct sockaddr_in server_addr;
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        
        if (inet_pton(AF_INET, host, &server_addr.sin_addr) <= 0) {
            close(client->socket_fd);
            pthread_mutex_unlock(&client->mutex);
            set_error("Invalid server address");
            return false;
        }
        
        if (connect(client->socket_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
            close(client->socket_fd);
            pthread_mutex_unlock(&client->mutex);
            set_error("Failed to connect to server");
            return false;
        }
    }
    
    client->is_connected = true;
    pthread_mutex_unlock(&client->mutex);
    
    log_message(2, "Connected to %s:%d", host, port);
    return true;
}

void rpc_client_disconnect(RPCClient* client) {
    if (!client) return;
    
    pthread_mutex_lock(&client->mutex);
    
    if (client->socket_fd >= 0) {
        close(client->socket_fd);
        client->socket_fd = -1;
    }
    
    client->is_connected = false;
    pthread_mutex_unlock(&client->mutex);
    
    log_message(2, "Disconnected from server");
}

bool rpc_client_is_connected(RPCClient* client) {
    if (!client) return false;
    
    pthread_mutex_lock(&client->mutex);
    bool connected = client->is_connected;
    pthread_mutex_unlock(&client->mutex);
    
    return connected;
}

char* rpc_client_call_method(RPCClient* client, 
                            const char* service_name,
                            const char* method_name, 
                            const char* request_data,
                            size_t request_size,
                            size_t* response_size) {
    if (!client || !service_name || !method_name || !request_data || !response_size) {
        set_error("Invalid parameters");
        return NULL;
    }
    
    if (!client->is_connected) {
        if (!rpc_client_connect(client)) {
            return NULL;
        }
    }
    
    clock_t start_time = clock();
    
    // Create RPC request based on protocol
    char* rpc_request = NULL;
    size_t rpc_request_size = 0;
    
    if (client->config.protocol == RPC_PROTOCOL_THRIFT) {
        // Thrift binary protocol implementation
        rpc_request_size = 4 + strlen(method_name) + 1 + 4 + request_size;
        rpc_request = malloc(rpc_request_size);
        if (!rpc_request) {
            set_error("Memory allocation failed");
            return NULL;
        }
        
        // Simple Thrift binary protocol format
        char* ptr = rpc_request;
        *(uint32_t*)ptr = htonl(strlen(method_name));
        ptr += 4;
        strcpy(ptr, method_name);
        ptr += strlen(method_name);
        *ptr++ = 1; // Message type: CALL
        *(uint32_t*)ptr = htonl(request_size);
        ptr += 4;
        memcpy(ptr, request_data, request_size);
        
    } else if (client->config.protocol == RPC_PROTOCOL_PROTOBUF) {
        // Protocol Buffers implementation
        rpc_request_size = strlen(service_name) + 1 + strlen(method_name) + 1 + 4 + request_size;
        rpc_request = malloc(rpc_request_size);
        if (!rpc_request) {
            set_error("Memory allocation failed");
            return NULL;
        }
        
        char* ptr = rpc_request;
        strcpy(ptr, service_name);
        ptr += strlen(service_name) + 1;
        strcpy(ptr, method_name);
        ptr += strlen(method_name) + 1;
        *(uint32_t*)ptr = htonl(request_size);
        ptr += 4;
        memcpy(ptr, request_data, request_size);
        
    } else if (client->config.protocol == RPC_PROTOCOL_JSON_RPC) {
        // JSON-RPC 2.0 implementation
        char* json_template = "{\"jsonrpc\":\"2.0\",\"method\":\"%s.%s\",\"params\":%s,\"id\":1}";
        rpc_request_size = strlen(json_template) + strlen(service_name) + strlen(method_name) + request_size + 1;
        rpc_request = malloc(rpc_request_size);
        if (!rpc_request) {
            set_error("Memory allocation failed");
            return NULL;
        }
        
        snprintf(rpc_request, rpc_request_size, json_template, service_name, method_name, request_data);
        rpc_request_size = strlen(rpc_request);
    }
    
    // Send request
    pthread_mutex_lock(&client->mutex);
    
    if (send(client->socket_fd, rpc_request, rpc_request_size, 0) != (ssize_t)rpc_request_size) {
        pthread_mutex_unlock(&client->mutex);
        free(rpc_request);
        set_error("Failed to send request");
        return NULL;
    }
    
    // Receive response
    char* response_buffer = malloc(MAX_MESSAGE_SIZE);
    if (!response_buffer) {
        pthread_mutex_unlock(&client->mutex);
        free(rpc_request);
        set_error("Memory allocation failed");
        return NULL;
    }
    
    ssize_t received = recv(client->socket_fd, response_buffer, MAX_MESSAGE_SIZE, 0);
    pthread_mutex_unlock(&client->mutex);
    
    free(rpc_request);
    
    if (received <= 0) {
        free(response_buffer);
        set_error("Failed to receive response");
        return NULL;
    }
    
    *response_size = received;
    
    // Update metrics
    clock_t end_time = clock();
    double response_time = ((double)(end_time - start_time)) / CLOCKS_PER_SEC * 1000.0;
    
    pthread_mutex_lock(&client->mutex);
    client->request_count++;
    client->total_response_time += response_time;
    pthread_mutex_unlock(&client->mutex);
    
    log_message(3, "Method %s.%s completed in %.2fms", service_name, method_name, response_time);
    
    return response_buffer;
}

// RPC Server implementation
struct RPCServer {
    RPCServerConfig config;
    int server_socket;
    bool is_running;
    pthread_t* worker_threads;
    pthread_mutex_t mutex;
    RPCService services[MAX_SERVICES];
    int service_count;
    struct {
        char service_name[MAX_SERVICE_NAME_LENGTH];
        char method_name[MAX_METHOD_NAME_LENGTH];
        RPCMethodHandler handler;
    } method_handlers[MAX_SERVICES * MAX_METHODS_PER_SERVICE];
    int handler_count;
};

RPCServer* rpc_server_create(const RPCServerConfig* config) {
    if (!config) {
        set_error("Invalid server configuration");
        return NULL;
    }
    
    RPCServer* server = calloc(1, sizeof(RPCServer));
    if (!server) {
        set_error("Memory allocation failed");
        return NULL;
    }
    
    memcpy(&server->config, config, sizeof(RPCServerConfig));
    server->server_socket = -1;
    server->is_running = false;
    pthread_mutex_init(&server->mutex, NULL);
    
    log_message(2, "Created RPC server on %s:%d", config->bind_address, config->port);
    return server;
}

void rpc_server_destroy(RPCServer* server) {
    if (!server) return;
    
    if (server->is_running) {
        rpc_server_stop(server);
    }
    
    pthread_mutex_destroy(&server->mutex);
    free(server);
    log_message(2, "Destroyed RPC server");
}

static void* server_worker_thread(void* arg) {
    RPCServer* server = (RPCServer*)arg;
    // Worker thread implementation for handling client connections
    // This would be expanded based on specific protocol requirements
    return NULL;
}

bool rpc_server_start(RPCServer* server) {
    if (!server) {
        set_error("Invalid server");
        return false;
    }
    
    pthread_mutex_lock(&server->mutex);
    
    if (server->is_running) {
        pthread_mutex_unlock(&server->mutex);
        return true;
    }
    
    // Create server socket
    server->server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server->server_socket < 0) {
        pthread_mutex_unlock(&server->mutex);
        set_error("Failed to create server socket");
        return false;
    }
    
    // Set socket options
    int opt = 1;
    setsockopt(server->server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    // Bind socket
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(server->config.port);
    
    if (bind(server->server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(server->server_socket);
        pthread_mutex_unlock(&server->mutex);
        set_error("Failed to bind server socket");
        return false;
    }
    
    // Start listening
    if (listen(server->server_socket, 10) < 0) {
        close(server->server_socket);
        pthread_mutex_unlock(&server->mutex);
        set_error("Failed to listen on server socket");
        return false;
    }
    
    // Create worker threads
    server->worker_threads = malloc(server->config.worker_threads * sizeof(pthread_t));
    if (!server->worker_threads) {
        close(server->server_socket);
        pthread_mutex_unlock(&server->mutex);
        set_error("Failed to allocate worker threads");
        return false;
    }
    
    for (int i = 0; i < server->config.worker_threads; i++) {
        if (pthread_create(&server->worker_threads[i], NULL, server_worker_thread, server) != 0) {
            // Cleanup already created threads
            for (int j = 0; j < i; j++) {
                pthread_cancel(server->worker_threads[j]);
                pthread_join(server->worker_threads[j], NULL);
            }
            free(server->worker_threads);
            close(server->server_socket);
            pthread_mutex_unlock(&server->mutex);
            set_error("Failed to create worker threads");
            return false;
        }
    }
    
    server->is_running = true;
    pthread_mutex_unlock(&server->mutex);
    
    log_message(2, "RPC server started on %s:%d with %d worker threads", 
                server->config.bind_address, server->config.port, server->config.worker_threads);
    return true;
}

void rpc_server_stop(RPCServer* server) {
    if (!server) return;
    
    pthread_mutex_lock(&server->mutex);
    
    if (!server->is_running) {
        pthread_mutex_unlock(&server->mutex);
        return;
    }
    
    server->is_running = false;
    
    // Stop worker threads
    if (server->worker_threads) {
        for (int i = 0; i < server->config.worker_threads; i++) {
            pthread_cancel(server->worker_threads[i]);
            pthread_join(server->worker_threads[i], NULL);
        }
        free(server->worker_threads);
        server->worker_threads = NULL;
    }
    
    // Close server socket
    if (server->server_socket >= 0) {
        close(server->server_socket);
        server->server_socket = -1;
    }
    
    pthread_mutex_unlock(&server->mutex);
    
    log_message(2, "RPC server stopped");
}

bool rpc_server_is_running(RPCServer* server) {
    if (!server) return false;
    
    pthread_mutex_lock(&server->mutex);
    bool running = server->is_running;
    pthread_mutex_unlock(&server->mutex);
    
    return running;
}

bool rpc_server_register_service(RPCServer* server, const RPCService* service) {
    if (!server || !service) {
        set_error("Invalid parameters");
        return false;
    }
    
    pthread_mutex_lock(&server->mutex);
    
    if (server->service_count >= MAX_SERVICES) {
        pthread_mutex_unlock(&server->mutex);
        set_error("Maximum number of services reached");
        return false;
    }
    
    memcpy(&server->services[server->service_count], service, sizeof(RPCService));
    server->service_count++;
    
    pthread_mutex_unlock(&server->mutex);
    
    log_message(2, "Registered service: %s with %d methods", service->name, service->method_count);
    return true;
}

bool rpc_server_register_method(RPCServer* server,
                               const char* service_name,
                               const char* method_name,
                               RPCMethodHandler handler) {
    if (!server || !service_name || !method_name || !handler) {
        set_error("Invalid parameters");
        return false;
    }
    
    pthread_mutex_lock(&server->mutex);
    
    if (server->handler_count >= MAX_SERVICES * MAX_METHODS_PER_SERVICE) {
        pthread_mutex_unlock(&server->mutex);
        set_error("Maximum number of method handlers reached");
        return false;
    }
    
    strncpy(server->method_handlers[server->handler_count].service_name, service_name, MAX_SERVICE_NAME_LENGTH - 1);
    strncpy(server->method_handlers[server->handler_count].method_name, method_name, MAX_METHOD_NAME_LENGTH - 1);
    server->method_handlers[server->handler_count].handler = handler;
    server->handler_count++;
    
    pthread_mutex_unlock(&server->mutex);
    
    log_message(2, "Registered method handler: %s.%s", service_name, method_name);
    return true;
}

// Code generation implementation
struct RPCCodeGenerator {
    RPCCodeGenOptions options;
    RPCService services[MAX_SERVICES];
    int service_count;
    char template_dir[512];
    char output_files[64][512];
    int output_file_count;
};

RPCCodeGenerator* rpc_codegen_create(const RPCCodeGenOptions* options) {
    if (!options) {
        set_error("Invalid code generation options");
        return NULL;
    }
    
    RPCCodeGenerator* generator = calloc(1, sizeof(RPCCodeGenerator));
    if (!generator) {
        set_error("Memory allocation failed");
        return NULL;
    }
    
    memcpy(&generator->options, options, sizeof(RPCCodeGenOptions));
    
    // Create output directory if it doesn't exist
    struct stat st = {0};
    if (stat(options->output_dir, &st) == -1) {
        if (mkdir(options->output_dir, 0755) != 0) {
            free(generator);
            set_error("Failed to create output directory");
            return NULL;
        }
    }
    
    log_message(2, "Created code generator for %s protocol", 
                options->protocol == RPC_PROTOCOL_THRIFT ? "Thrift" : 
                options->protocol == RPC_PROTOCOL_PROTOBUF ? "Protobuf" : "Unknown");
    return generator;
}

void rpc_codegen_destroy(RPCCodeGenerator* generator) {
    if (!generator) return;
    
    free(generator);
    log_message(2, "Destroyed code generator");
}

bool rpc_codegen_parse_thrift(RPCCodeGenerator* generator, const char* thrift_file) {
    if (!generator || !thrift_file) {
        set_error("Invalid parameters");
        return false;
    }
    
    FILE* file = fopen(thrift_file, "r");
    if (!file) {
        set_error("Failed to open Thrift file");
        return false;
    }
    
    // Simple Thrift parser (this would be much more complex in a real implementation)
    char line[1024];
    RPCService* current_service = NULL;
    
    while (fgets(line, sizeof(line), file)) {
        // Remove whitespace and comments
        char* comment = strstr(line, "//");
        if (comment) *comment = '\0';
        
        // Parse service definition
        if (strstr(line, "service ")) {
            if (generator->service_count >= MAX_SERVICES) {
                fclose(file);
                set_error("Maximum number of services reached");
                return false;
            }
            
            current_service = &generator->services[generator->service_count];
            generator->service_count++;
            current_service->protocol = RPC_PROTOCOL_THRIFT;
            current_service->method_count = 0;
            
            // Extract service name
            char* service_start = strstr(line, "service ") + 8;
            char* service_end = strstr(service_start, " ");
            if (service_end) {
                size_t name_len = service_end - service_start;
                strncpy(current_service->name, service_start, 
                       name_len < MAX_SERVICE_NAME_LENGTH - 1 ? name_len : MAX_SERVICE_NAME_LENGTH - 1);
            }
        }
        // Parse method definition (simplified)
        else if (current_service && strstr(line, "(") && strstr(line, ")")) {
            if (current_service->method_count >= MAX_METHODS_PER_SERVICE) {
                continue;
            }
            
            RPCMethod* method = &current_service->methods[current_service->method_count];
            current_service->method_count++;
            
            // Extract method name (very simplified parsing)
            char* method_start = strstr(line, " ") + 1;
            char* method_end = strstr(method_start, "(");
            if (method_end) {
                size_t name_len = method_end - method_start;
                strncpy(method->name, method_start,
                       name_len < MAX_METHOD_NAME_LENGTH - 1 ? name_len : MAX_METHOD_NAME_LENGTH - 1);
            }
        }
    }
    
    fclose(file);
    log_message(2, "Parsed Thrift file: %s (%d services)", thrift_file, generator->service_count);
    return true;
}

bool rpc_codegen_parse_protobuf(RPCCodeGenerator* generator, const char* proto_file) {
    if (!generator || !proto_file) {
        set_error("Invalid parameters");
        return false;
    }
    
    FILE* file = fopen(proto_file, "r");
    if (!file) {
        set_error("Failed to open Proto file");
        return false;
    }
    
    // Simple Proto parser (this would be much more complex in a real implementation)
    char line[1024];
    RPCService* current_service = NULL;
    
    while (fgets(line, sizeof(line), file)) {
        // Remove whitespace and comments
        char* comment = strstr(line, "//");
        if (comment) *comment = '\0';
        
        // Parse service definition
        if (strstr(line, "service ")) {
            if (generator->service_count >= MAX_SERVICES) {
                fclose(file);
                set_error("Maximum number of services reached");
                return false;
            }
            
            current_service = &generator->services[generator->service_count];
            generator->service_count++;
            current_service->protocol = RPC_PROTOCOL_PROTOBUF;
            current_service->method_count = 0;
            
            // Extract service name
            char* service_start = strstr(line, "service ") + 8;
            char* service_end = strstr(service_start, " ");
            if (service_end) {
                size_t name_len = service_end - service_start;
                strncpy(current_service->name, service_start,
                       name_len < MAX_SERVICE_NAME_LENGTH - 1 ? name_len : MAX_SERVICE_NAME_LENGTH - 1);
            }
        }
        // Parse RPC method definition
        else if (current_service && strstr(line, "rpc ")) {
            if (current_service->method_count >= MAX_METHODS_PER_SERVICE) {
                continue;
            }
            
            RPCMethod* method = &current_service->methods[current_service->method_count];
            current_service->method_count++;
            
            // Extract method name (simplified parsing)
            char* rpc_start = strstr(line, "rpc ") + 4;
            char* method_end = strstr(rpc_start, "(");
            if (method_end) {
                size_t name_len = method_end - rpc_start;
                strncpy(method->name, rpc_start,
                       name_len < MAX_METHOD_NAME_LENGTH - 1 ? name_len : MAX_METHOD_NAME_LENGTH - 1);
            }
        }
    }
    
    fclose(file);
    log_message(2, "Parsed Proto file: %s (%d services)", proto_file, generator->service_count);
    return true;
}

bool rpc_codegen_generate_code(RPCCodeGenerator* generator) {
    if (!generator) {
        set_error("Invalid generator");
        return false;
    }
    
    // Generate client code
    if (generator->options.generate_client) {
        char client_file[512];
        snprintf(client_file, sizeof(client_file), "%s/rpc_client.c", generator->options.output_dir);
        
        FILE* file = fopen(client_file, "w");
        if (!file) {
            set_error("Failed to create client file");
            return false;
        }
        
        // Generate client code template
        fprintf(file, "// Generated RPC Client Code\n");
        fprintf(file, "#include \"rpc_utils.h\"\n\n");
        
        for (int i = 0; i < generator->service_count; i++) {
            RPCService* service = &generator->services[i];
            
            for (int j = 0; j < service->method_count; j++) {
                RPCMethod* method = &service->methods[j];
                
                fprintf(file, "char* %s_%s(RPCClient* client, const char* request_json, size_t* response_size) {\n",
                       service->name, method->name);
                fprintf(file, "    return rpc_client_call_method(client, \"%s\", \"%s\", request_json, strlen(request_json), response_size);\n",
                       service->name, method->name);
                fprintf(file, "}\n\n");
            }
        }
        
        fclose(file);
        
        strcpy(generator->output_files[generator->output_file_count++], client_file);
        log_message(2, "Generated client code: %s", client_file);
    }
    
    // Generate server code
    if (generator->options.generate_server) {
        char server_file[512];
        snprintf(server_file, sizeof(server_file), "%s/rpc_server.c", generator->options.output_dir);
        
        FILE* file = fopen(server_file, "w");
        if (!file) {
            set_error("Failed to create server file");
            return false;
        }
        
        // Generate server code template
        fprintf(file, "// Generated RPC Server Code\n");
        fprintf(file, "#include \"rpc_utils.h\"\n\n");
        
        for (int i = 0; i < generator->service_count; i++) {
            RPCService* service = &generator->services[i];
            
            for (int j = 0; j < service->method_count; j++) {
                RPCMethod* method = &service->methods[j];
                
                fprintf(file, "// Implement this method handler\n");
                fprintf(file, "char* handle_%s_%s(const char* request_data, size_t request_size, size_t* response_size) {\n",
                       service->name, method->name);
                fprintf(file, "    // TODO: Implement %s.%s logic\n", service->name, method->name);
                fprintf(file, "    *response_size = 0;\n");
                fprintf(file, "    return NULL;\n");
                fprintf(file, "}\n\n");
            }
        }
        
        fclose(file);
        
        strcpy(generator->output_files[generator->output_file_count++], server_file);
        log_message(2, "Generated server code: %s", server_file);
    }
    
    return true;
}

char* rpc_codegen_compile_to_so(RPCCodeGenerator* generator, const char* output_file) {
    if (!generator || !output_file) {
        set_error("Invalid parameters");
        return NULL;
    }
    
    // Create compilation command
    char compile_cmd[2048];
    snprintf(compile_cmd, sizeof(compile_cmd), 
             "gcc -shared -fPIC -O2 -o %s", output_file);
    
    // Add all generated source files
    for (int i = 0; i < generator->output_file_count; i++) {
        strcat(compile_cmd, " ");
        strcat(compile_cmd, generator->output_files[i]);
    }
    
    // Add libraries
    strcat(compile_cmd, " -lpthread -ldl");
    
    log_message(2, "Compiling: %s", compile_cmd);
    
    int result = system(compile_cmd);
    if (result != 0) {
        set_error("Compilation failed");
        return NULL;
    }
    
    // Make executable
    char chmod_cmd[512];
    snprintf(chmod_cmd, sizeof(chmod_cmd), "chmod 755 %s", output_file);
    system(chmod_cmd);
    
    log_message(2, "Successfully compiled to: %s", output_file);
    return strdup(output_file);
}

// Dynamic loading and invocation
void* rpc_load_generated_library(const char* so_file) {
    if (!so_file) {
        set_error("Invalid SO file path");
        return NULL;
    }
    
    void* handle = dlopen(so_file, RTLD_LAZY);
    if (!handle) {
        set_error(dlerror());
        return NULL;
    }
    
    log_message(2, "Loaded RPC library: %s", so_file);
    return handle;
}

void rpc_unload_library(void* handle) {
    if (!handle) return;
    
    dlclose(handle);
    log_message(2, "Unloaded RPC library");
}

char* rpc_invoke_method(void* handle, 
                       const char* method_name,
                       const char* args_json,
                       size_t* response_size) {
    if (!handle || !method_name || !args_json || !response_size) {
        set_error("Invalid parameters");
        return NULL;
    }
    
    // Look up the method in the loaded library
    typedef char* (*MethodFunc)(const char*, size_t*);
    MethodFunc method_func = (MethodFunc)dlsym(handle, method_name);
    
    if (!method_func) {
        set_error("Method not found in library");
        return NULL;
    }
    
    // Call the method
    char* result = method_func(args_json, response_size);
    
    log_message(3, "Invoked method %s with %zu byte response", method_name, *response_size);
    return result;
}

// Utility functions
const char* rpc_get_last_error(void) {
    return g_rpc_error;
}

void rpc_set_log_level(int level) {
    if (level >= 0 && level <= 3) {
        g_log_level = level;
        log_message(2, "Log level set to %d", level);
    }
}

bool rpc_validate_endpoint(const char* endpoint) {
    if (!endpoint) return false;
    
    // Basic validation for protocol://host:port format
    char protocol[32], host[256];
    int port;
    
    return sscanf(endpoint, "%31[^:]://%255[^:]:%d", protocol, host, &port) == 3;
}

// Configuration helpers
RPCClientConfig* rpc_create_default_client_config(void) {
    RPCClientConfig* config = calloc(1, sizeof(RPCClientConfig));
    if (!config) {
        set_error("Memory allocation failed");
        return NULL;
    }
    
    strcpy(config->endpoint, "tcp://localhost:9090");
    config->protocol = RPC_PROTOCOL_THRIFT;
    config->transport = RPC_TRANSPORT_TCP;
    config->format = RPC_FORMAT_BINARY;
    config->timeout_ms = 5000;
    config->retry_count = 3;
    config->use_compression = false;
    config->use_encryption = false;
    
    return config;
}

RPCServerConfig* rpc_create_default_server_config(void) {
    RPCServerConfig* config = calloc(1, sizeof(RPCServerConfig));
    if (!config) {
        set_error("Memory allocation failed");
        return NULL;
    }
    
    strcpy(config->bind_address, "0.0.0.0");
    config->port = 9090;
    config->protocol = RPC_PROTOCOL_THRIFT;
    config->transport = RPC_TRANSPORT_TCP;
    config->format = RPC_FORMAT_BINARY;
    config->max_connections = 100;
    config->worker_threads = 4;
    config->use_compression = false;
    config->use_encryption = false;
    
    return config;
}

void rpc_free_config(void* config) {
    if (config) {
        free(config);
    }
}

// Thrift-specific operations
bool rpc_thrift_init(void) {
    pthread_mutex_lock(&g_rpc_mutex);
    
    if (g_thrift_initialized) {
        pthread_mutex_unlock(&g_rpc_mutex);
        return true;
    }
    
    // Initialize Thrift library (if available)
    g_thrift_initialized = true;
    pthread_mutex_unlock(&g_rpc_mutex);
    
    log_message(2, "Thrift library initialized");
    return true;
}

void rpc_thrift_cleanup(void) {
    pthread_mutex_lock(&g_rpc_mutex);
    
    if (!g_thrift_initialized) {
        pthread_mutex_unlock(&g_rpc_mutex);
        return;
    }
    
    g_thrift_initialized = false;
    pthread_mutex_unlock(&g_rpc_mutex);
    
    log_message(2, "Thrift library cleaned up");
}

char* rpc_thrift_compile_idl(const char* thrift_file, const char* output_dir, const char* language) {
    if (!thrift_file || !output_dir || !language) {
        set_error("Invalid parameters");
        return NULL;
    }
    
    char compile_cmd[1024];
    snprintf(compile_cmd, sizeof(compile_cmd), 
             "thrift --gen %s -out %s %s", language, output_dir, thrift_file);
    
    log_message(2, "Compiling Thrift IDL: %s", compile_cmd);
    
    int result = system(compile_cmd);
    if (result != 0) {
        set_error("Thrift compilation failed");
        return NULL;
    }
    
    return strdup(output_dir);
}

// Protobuf-specific operations
bool rpc_protobuf_init(void) {
    pthread_mutex_lock(&g_rpc_mutex);
    
    if (g_protobuf_initialized) {
        pthread_mutex_unlock(&g_rpc_mutex);
        return true;
    }
    
    // Initialize Protobuf library (if available)
    g_protobuf_initialized = true;
    pthread_mutex_unlock(&g_rpc_mutex);
    
    log_message(2, "Protobuf library initialized");
    return true;
}

void rpc_protobuf_cleanup(void) {
    pthread_mutex_lock(&g_rpc_mutex);
    
    if (!g_protobuf_initialized) {
        pthread_mutex_unlock(&g_rpc_mutex);
        return;
    }
    
    g_protobuf_initialized = false;
    pthread_mutex_unlock(&g_rpc_mutex);
    
    log_message(2, "Protobuf library cleaned up");
}

char* rpc_protobuf_compile_proto(const char* proto_file, const char* output_dir, const char* language) {
    if (!proto_file || !output_dir || !language) {
        set_error("Invalid parameters");
        return NULL;
    }
    
    char compile_cmd[1024];
    snprintf(compile_cmd, sizeof(compile_cmd), 
             "protoc --%s_out=%s %s", language, output_dir, proto_file);
    
    log_message(2, "Compiling Proto file: %s", compile_cmd);
    
    int result = system(compile_cmd);
    if (result != 0) {
        set_error("Protobuf compilation failed");
        return NULL;
    }
    
    return strdup(output_dir);
}

// Configuration helper functions (missing from the main implementation)
bool rpc_client_config_set_endpoint(RPCClientConfig* config, const char* endpoint) {
    if (!config || !endpoint) {
        set_error("Invalid client config or endpoint");
        return false;
    }
    
    strncpy(config->endpoint, endpoint, sizeof(config->endpoint) - 1);
    config->endpoint[sizeof(config->endpoint) - 1] = '\0';
    return true;
}

bool rpc_client_config_set_protocol(RPCClientConfig* config, int protocol) {
    if (!config) {
        set_error("Invalid client config");
        return false;
    }
    
    config->protocol = (RPCProtocol)protocol;
    return true;
}

bool rpc_client_config_set_timeout(RPCClientConfig* config, int timeout_ms) {
    if (!config) {
        set_error("Invalid client config");
        return false;
    }
    
    config->timeout_ms = timeout_ms;
    return true;
}

bool rpc_server_config_set_port(RPCServerConfig* config, int port) {
    if (!config) {
        set_error("Invalid server config");
        return false;
    }
    
    config->port = port;
    return true;
}

bool rpc_server_config_set_protocol(RPCServerConfig* config, int protocol) {
    if (!config) {
        set_error("Invalid server config");
        return false;
    }
    
    config->protocol = (RPCProtocol)protocol;
    return true;
}

const char* rpc_get_version(void) {
    return "1.0.0";
}

//=== Kuyil Integration Bridge Functions ===
// These functions provide proper Value-based wrappers for Kuyil VM integration

#ifdef KUYIL_INTEGRATION
// Include Kuyil VM headers for Value type
typedef enum {
    VALUE_BOOL,
    VALUE_NIL,
    VALUE_NUMBER,
    VALUE_STRING,
    VALUE_ARRAY,
    VALUE_OBJECT
} ValueType;

typedef struct {
    ValueType type;
    union {
        bool boolean;
        double number;
        char* string;
        void* pointer;
    } as;
} KuyilValue;

// Helper functions for Kuyil integration
static const char* kuyil_value_to_string(KuyilValue* val) {
    if (!val || val->type != VALUE_STRING) return "";
    return val->as.string;
}

static int kuyil_value_to_int(KuyilValue* val) {
    if (!val) return 0;
    if (val->type == VALUE_NUMBER) return (int)val->as.number;
    if (val->type == VALUE_BOOL) return val->as.boolean ? 1 : 0;
    return 0;
}

static KuyilValue kuyil_ptr_to_value(void* ptr) {
    KuyilValue result;
    memset(&result, 0, sizeof(Value));
    result.type = VALUE_NUMBER;
    result.as.number = (double)(uintptr_t)ptr;
    return result;
}

static void* kuyil_value_to_ptr(KuyilValue* val) {
    if (!val || val->type != VALUE_NUMBER) return NULL;
    return (void*)(uintptr_t)val->as.number;
}

static KuyilValue kuyil_string_to_value(const char* str) {
    KuyilValue result;
    memset(&result, 0, sizeof(Value));
    result.type = VALUE_STRING;
    if (str) {
        result.as.string = strdup(str);
    } else {
        result.as.string = strdup("");
    }
    return result;
}

static KuyilValue kuyil_bool_to_value(bool b) {
    KuyilValue result;
    memset(&result, 0, sizeof(Value));
    result.type = VALUE_BOOL;
    result.as.boolean = b;
    return result;
}

// Kuyil-wrapped RPC functions
KuyilValue kuyil_rpc_create_default_client_config(int arg_count, KuyilValue* args) {
    (void)arg_count; (void)args;
    RPCClientConfig* config = rpc_create_default_client_config();
    return kuyil_ptr_to_value(config);
}

KuyilValue kuyil_rpc_get_last_error(int arg_count, KuyilValue* args) {
    (void)arg_count; (void)args;
    const char* error = rpc_get_last_error();
    return kuyil_string_to_value(error ? error : "");
}

KuyilValue kuyil_rpc_get_version(int arg_count, KuyilValue* args) {
    (void)arg_count; (void)args;
    const char* version = rpc_get_version();
    return kuyil_string_to_value(version ? version : "");
}

KuyilValue kuyil_rpc_client_config_set_endpoint(int arg_count, KuyilValue* args) {
    if (arg_count < 2) return kuyil_bool_to_value(false);
    
    RPCClientConfig* config = (RPCClientConfig*)kuyil_value_to_ptr(&args[0]);
    const char* endpoint = kuyil_value_to_string(&args[1]);
    
    bool success = rpc_client_config_set_endpoint(config, endpoint);
    return kuyil_bool_to_value(success);
}

KuyilValue kuyil_rpc_client_config_set_protocol(int arg_count, KuyilValue* args) {
    if (arg_count < 2) return kuyil_bool_to_value(false);
    
    RPCClientConfig* config = (RPCClientConfig*)kuyil_value_to_ptr(&args[0]);
    int protocol = kuyil_value_to_int(&args[1]);
    
    bool success = rpc_client_config_set_protocol(config, protocol);
    return kuyil_bool_to_value(success);
}

KuyilValue kuyil_rpc_client_config_set_timeout(int arg_count, KuyilValue* args) {
    if (arg_count < 2) return kuyil_bool_to_value(false);
    
    RPCClientConfig* config = (RPCClientConfig*)kuyil_value_to_ptr(&args[0]);
    int timeout = kuyil_value_to_int(&args[1]);
    
    bool success = rpc_client_config_set_timeout(config, timeout);
    return kuyil_bool_to_value(success);
}

#endif // KUYIL_INTEGRATION