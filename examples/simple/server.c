#include "../../rpc_utils.h"
#include <stdio.h>
#include <signal.h>

static RPCServer* g_server = NULL;

void signal_handler(int sig) {
    if (g_server) {
        printf("\nShutting down server...\n");
        rpc_server_stop(g_server);
    }
}

char* handle_add(const char* request_data, size_t request_size, size_t* response_size) {
    // Parse JSON request (simplified)
    printf("Add method called with: %.*s\n", (int)request_size, request_data);
    
    // Return JSON response
    const char* response = "{\"result\": 15}";
    *response_size = strlen(response);
    return strdup(response);
}

int main() {
    printf("RPC Server Example\n");
    
    signal(SIGINT, signal_handler);
    
    // Create server config
    RPCServerConfig* config = rpc_create_default_server_config();
    config->port = 9090;
    
    // Create server
    g_server = rpc_server_create(config);
    
    // Register method handler
    rpc_server_register_method(g_server, "Calculator", "add", handle_add);
    
    if (rpc_server_start(g_server)) {
        printf("Server running on port %d\n", config->port);
        printf("Press Ctrl+C to stop\n");
        
        // Keep server running
        while (rpc_server_is_running(g_server)) {
            sleep(1);
        }
    } else {
        printf("Failed to start server: %s\n", rpc_get_last_error());
    }
    
    rpc_server_destroy(g_server);
    rpc_free_config(config);
    
    return 0;
}
