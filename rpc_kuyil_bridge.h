#ifndef RPC_KUYIL_BRIDGE_H
#define RPC_KUYIL_BRIDGE_H

#include "../../../kuyil-lang/src/vm.h"

// RPC-Kuyil bridge functions
// These functions provide proper Value-based wrappers for RPC functionality

// Client configuration functions
Value kuyil_rpc_create_default_client_config(int arg_count, Value* args);
Value kuyil_rpc_client_config_set_endpoint(int arg_count, Value* args);
Value kuyil_rpc_client_config_set_protocol(int arg_count, Value* args);
Value kuyil_rpc_client_config_set_timeout(int arg_count, Value* args);

// Client functions
Value kuyil_rpc_client_create(int arg_count, Value* args);
Value kuyil_rpc_client_connect(int arg_count, Value* args);
Value kuyil_rpc_client_disconnect(int arg_count, Value* args);
Value kuyil_rpc_client_destroy(int arg_count, Value* args);

// Server configuration functions
Value kuyil_rpc_create_default_server_config(int arg_count, Value* args);
Value kuyil_rpc_server_config_set_port(int arg_count, Value* args);

// Utility functions
Value kuyil_rpc_get_last_error(int arg_count, Value* args);
Value kuyil_rpc_get_version(int arg_count, Value* args);
Value kuyil_rpc_free_config(int arg_count, Value* args);

// Code generation functions
Value kuyil_rpc_codegen_create(int arg_count, Value* args);
Value kuyil_rpc_codegen_destroy(int arg_count, Value* args);

#endif // RPC_KUYIL_BRIDGE_H