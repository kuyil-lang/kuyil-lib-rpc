#include "../../rpc_utils.h"
#include <stdio.h>

int main() {
    printf("RPC Client Example\n");
    
    // Create client config
    RPCClientConfig* config = rpc_create_default_client_config();
    strcpy(config->endpoint, "tcp://localhost:9090");
    
    // Create client
    RPCClient* client = rpc_client_create(config);
    
    if (rpc_client_connect(client)) {
        printf("Connected to server\n");
        
        // Call method
        const char* request = "{\"a\": 10, \"b\": 5}";
        size_t response_size;
        char* response = rpc_client_call_method(client, "Calculator", "add", 
                                               request, strlen(request), &response_size);
        
        if (response) {
            printf("Response: %.*s\n", (int)response_size, response);
            free(response);
        } else {
            printf("Error: %s\n", rpc_get_last_error());
        }
        
        rpc_client_disconnect(client);
    } else {
        printf("Failed to connect: %s\n", rpc_get_last_error());
    }
    
    rpc_client_destroy(client);
    rpc_free_config(config);
    
    return 0;
}
