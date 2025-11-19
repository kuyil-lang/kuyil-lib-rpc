// RPC-Kuyil Integration Bridge
// This provides proper Value-based wrappers for RPC functions

#include "rpc_utils.h"
#include "../../src/vm.h"
#include <string.h>

// Helper function to convert Value to string
const char* value_to_string(Value* val) {
    if (!val || val->type != VALUE_STRING) return "";
    return val->as.string;
}

// Helper function to convert Value to integer
int value_to_int(Value* val) {
    if (!val) return 0;
    if (val->type == VALUE_NUMBER) return (int)val->as.number;
    if (val->type == VALUE_BOOL) return val->as.boolean ? 1 : 0;
    return 0;
}

// Helper function to convert pointer to Value
Value ptr_to_value(void* ptr) {
    Value result;
    memset(&result, 0, sizeof(Value));
    result.type = VALUE_NUMBER;
    result.as.number = (double)(uintptr_t)ptr;
    return result;
}

// Helper function to convert Value to pointer
void* value_to_ptr(Value* val) {
    if (!val || val->type != VALUE_NUMBER) return NULL;
    return (void*)(uintptr_t)val->as.number;
}

// Helper function to create string Value
Value string_to_value(const char* str) {
    Value result;
    memset(&result, 0, sizeof(Value));
    result.type = VALUE_STRING;
    if (str) {
        result.as.string = strdup(str);
    } else {
        result.as.string = strdup("");
    }
    return result;
}

// Helper function to create boolean Value  
Value bool_to_value(bool b) {
    Value result;
    memset(&result, 0, sizeof(Value));
    result.type = VALUE_BOOL;
    result.as.boolean = b;
    return result;
}

//=== RPC Bridge Functions ===

// Client configuration functions
Value kuyil_rpc_create_default_client_config(int arg_count, Value* args) {
    (void)arg_count; (void)args;
    RPCClientConfig* config = rpc_create_default_client_config();
    return ptr_to_value(config);
}

Value kuyil_rpc_client_config_set_endpoint(int arg_count, Value* args) {
    if (arg_count < 2) return bool_to_value(false);
    
    RPCClientConfig* config = (RPCClientConfig*)value_to_ptr(&args[0]);
    const char* endpoint = value_to_string(&args[1]);
    
    bool success = rpc_client_config_set_endpoint(config, endpoint);
    return bool_to_value(success);
}

Value kuyil_rpc_client_config_set_protocol(int arg_count, Value* args) {
    if (arg_count < 2) return bool_to_value(false);
    
    RPCClientConfig* config = (RPCClientConfig*)value_to_ptr(&args[0]);
    int protocol = value_to_int(&args[1]);
    
    bool success = rpc_client_config_set_protocol(config, protocol);
    return bool_to_value(success);
}

Value kuyil_rpc_client_config_set_timeout(int arg_count, Value* args) {
    if (arg_count < 2) return bool_to_value(false);
    
    RPCClientConfig* config = (RPCClientConfig*)value_to_ptr(&args[0]);
    int timeout = value_to_int(&args[1]);
    
    bool success = rpc_client_config_set_timeout(config, timeout);
    return bool_to_value(success);
}

// Client functions
Value kuyil_rpc_client_create(int arg_count, Value* args) {
    if (arg_count < 1) return ptr_to_value(NULL);
    
    RPCClientConfig* config = (RPCClientConfig*)value_to_ptr(&args[0]);
    RPCClient* client = rpc_client_create(config);
    return ptr_to_value(client);
}

Value kuyil_rpc_client_connect(int arg_count, Value* args) {
    if (arg_count < 1) return bool_to_value(false);
    
    RPCClient* client = (RPCClient*)value_to_ptr(&args[0]);
    bool success = rpc_client_connect(client);
    return bool_to_value(success);
}

Value kuyil_rpc_client_disconnect(int arg_count, Value* args) {
    if (arg_count < 1) return bool_to_value(false);
    
    RPCClient* client = (RPCClient*)value_to_ptr(&args[0]);
    rpc_client_disconnect(client);
    return bool_to_value(true);
}

Value kuyil_rpc_client_destroy(int arg_count, Value* args) {
    if (arg_count < 1) return bool_to_value(false);
    
    RPCClient* client = (RPCClient*)value_to_ptr(&args[0]);
    rpc_client_destroy(client);
    return bool_to_value(true);
}

// Server configuration functions
Value kuyil_rpc_create_default_server_config(int arg_count, Value* args) {
    (void)arg_count; (void)args;
    RPCServerConfig* config = rpc_create_default_server_config();
    return ptr_to_value(config);
}

Value kuyil_rpc_server_config_set_port(int arg_count, Value* args) {
    if (arg_count < 2) return bool_to_value(false);
    
    RPCServerConfig* config = (RPCServerConfig*)value_to_ptr(&args[0]);
    int port = value_to_int(&args[1]);
    
    bool success = rpc_server_config_set_port(config, port);
    return bool_to_value(success);
}

// Utility functions
Value kuyil_rpc_get_last_error(int arg_count, Value* args) {
    (void)arg_count; (void)args;
    const char* error = rpc_get_last_error();
    return string_to_value(error);
}

Value kuyil_rpc_get_version(int arg_count, Value* args) {
    (void)arg_count; (void)args;
    const char* version = rpc_get_version();
    return string_to_value(version);
}

Value kuyil_rpc_free_config(int arg_count, Value* args) {
    if (arg_count < 1) return bool_to_value(false);
    
    void* config = value_to_ptr(&args[0]);
    rpc_free_config(config);
    return bool_to_value(true);
}

// Code generation functions
Value kuyil_rpc_codegen_create(int arg_count, Value* args) {
    (void)arg_count; (void)args;
    // Create default options
    RPCCodeGenOptions options = {0};
    RPCCodeGenerator* generator = rpc_codegen_create(&options);
    return ptr_to_value(generator);
}

Value kuyil_rpc_codegen_destroy(int arg_count, Value* args) {
    if (arg_count < 1) return bool_to_value(false);
    
    RPCCodeGenerator* generator = (RPCCodeGenerator*)value_to_ptr(&args[0]);
    rpc_codegen_destroy(generator);
    return bool_to_value(true);
}

// Add more wrapper functions as needed...