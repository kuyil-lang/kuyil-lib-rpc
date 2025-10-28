#ifndef RPC_UTILS_H
#define RPC_UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Version information
#define RPC_UTILS_VERSION_MAJOR 1
#define RPC_UTILS_VERSION_MINOR 0
#define RPC_UTILS_VERSION_PATCH 0
#define RPC_UTILS_VERSION_STRING "1.0.0"

// Maximum limits
#define MAX_METHOD_NAME_LENGTH 128
#define MAX_SERVICE_NAME_LENGTH 128
#define MAX_ENDPOINT_LENGTH 512
#define MAX_MESSAGE_SIZE 65536
#define MAX_FIELD_COUNT 64
#define MAX_SERVICES 32
#define MAX_METHODS_PER_SERVICE 32
#define MAX_ERROR_LENGTH 512

// Forward declarations
typedef struct RPCClient RPCClient;
typedef struct RPCServer RPCServer;
typedef struct RPCService RPCService;
typedef struct RPCMethod RPCMethod;
typedef struct RPCMessage RPCMessage;
typedef struct RPCField RPCField;
typedef struct RPCCodeGenerator RPCCodeGenerator;

// RPC Protocol types
typedef enum {
    RPC_PROTOCOL_THRIFT = 0,
    RPC_PROTOCOL_PROTOBUF,
    RPC_PROTOCOL_GRPC,
    RPC_PROTOCOL_JSON_RPC
} RPCProtocol;

// RPC Transport types
typedef enum {
    RPC_TRANSPORT_HTTP = 0,
    RPC_TRANSPORT_TCP,
    RPC_TRANSPORT_UDP,
    RPC_TRANSPORT_WEBSOCKET
} RPCTransport;

// RPC Serialization formats
typedef enum {
    RPC_FORMAT_BINARY = 0,
    RPC_FORMAT_JSON,
    RPC_FORMAT_XML,
    RPC_FORMAT_MSGPACK
} RPCFormat;

// RPC Field types
typedef enum {
    RPC_FIELD_STRING = 0,
    RPC_FIELD_INT32,
    RPC_FIELD_INT64,
    RPC_FIELD_DOUBLE,
    RPC_FIELD_BOOL,
    RPC_FIELD_BYTES,
    RPC_FIELD_MESSAGE,
    RPC_FIELD_REPEATED_STRING,
    RPC_FIELD_REPEATED_INT32,
    RPC_FIELD_REPEATED_INT64,
    RPC_FIELD_REPEATED_DOUBLE,
    RPC_FIELD_REPEATED_BOOL,
    RPC_FIELD_REPEATED_MESSAGE
} RPCFieldType;

// RPC Field definition
struct RPCField {
    char name[MAX_METHOD_NAME_LENGTH];
    RPCFieldType type;
    int field_number;
    bool is_required;
    bool is_optional;
    bool is_repeated;
    char default_value[256];
};

// RPC Message definition
struct RPCMessage {
    char name[MAX_METHOD_NAME_LENGTH];
    RPCField fields[MAX_FIELD_COUNT];
    int field_count;
    bool is_request;
    bool is_response;
};

// RPC Method definition
struct RPCMethod {
    char name[MAX_METHOD_NAME_LENGTH];
    RPCMessage request_message;
    RPCMessage response_message;
    bool is_streaming;
    bool is_client_streaming;
    bool is_server_streaming;
};

// RPC Service definition
struct RPCService {
    char name[MAX_SERVICE_NAME_LENGTH];
    RPCMethod methods[MAX_METHODS_PER_SERVICE];
    int method_count;
    RPCProtocol protocol;
};

// RPC Client configuration
typedef struct {
    char endpoint[MAX_ENDPOINT_LENGTH];
    RPCProtocol protocol;
    RPCTransport transport;
    RPCFormat format;
    int timeout_ms;
    int retry_count;
    bool use_compression;
    bool use_encryption;
    char auth_token[256];
} RPCClientConfig;

// RPC Server configuration
typedef struct {
    char bind_address[256];
    int port;
    RPCProtocol protocol;
    RPCTransport transport;
    RPCFormat format;
    int max_connections;
    int worker_threads;
    bool use_compression;
    bool use_encryption;
    char cert_file[512];
    char key_file[512];
} RPCServerConfig;

// Code generation options
typedef struct {
    RPCProtocol protocol;
    char output_dir[512];
    char package_name[256];
    char namespace_name[256];
    bool generate_client;
    bool generate_server;
    bool generate_async;
    bool generate_tests;
    char language[32]; // "c", "cpp", "python", "go", etc.
} RPCCodeGenOptions;

// RPC Client operations
RPCClient* rpc_client_create(const RPCClientConfig* config);
void rpc_client_destroy(RPCClient* client);
bool rpc_client_connect(RPCClient* client);
void rpc_client_disconnect(RPCClient* client);
bool rpc_client_is_connected(RPCClient* client);

// Generic method invocation
char* rpc_client_call_method(RPCClient* client, 
                            const char* service_name,
                            const char* method_name, 
                            const char* request_data,
                            size_t request_size,
                            size_t* response_size);

// Async method invocation
typedef void (*RPCCallbackFunc)(const char* response_data, size_t response_size, void* user_data);
int rpc_client_call_async(RPCClient* client,
                         const char* service_name,
                         const char* method_name,
                         const char* request_data,
                         size_t request_size,
                         RPCCallbackFunc callback,
                         void* user_data);

// RPC Server operations
RPCServer* rpc_server_create(const RPCServerConfig* config);
void rpc_server_destroy(RPCServer* server);
bool rpc_server_start(RPCServer* server);
void rpc_server_stop(RPCServer* server);
bool rpc_server_is_running(RPCServer* server);

// Service registration
typedef char* (*RPCMethodHandler)(const char* request_data, size_t request_size, size_t* response_size);
bool rpc_server_register_service(RPCServer* server, const RPCService* service);
bool rpc_server_register_method(RPCServer* server,
                               const char* service_name,
                               const char* method_name,
                               RPCMethodHandler handler);

// Code generation
RPCCodeGenerator* rpc_codegen_create(const RPCCodeGenOptions* options);
void rpc_codegen_destroy(RPCCodeGenerator* generator);

// IDL parsing and generation
bool rpc_codegen_parse_thrift(RPCCodeGenerator* generator, const char* thrift_file);
bool rpc_codegen_parse_protobuf(RPCCodeGenerator* generator, const char* proto_file);
bool rpc_codegen_generate_code(RPCCodeGenerator* generator);
char* rpc_codegen_compile_to_so(RPCCodeGenerator* generator, const char* output_file);

// Dynamic loading and invocation
void* rpc_load_generated_library(const char* so_file);
void rpc_unload_library(void* handle);
char* rpc_invoke_method(void* handle, 
                       const char* method_name,
                       const char* args_json,
                       size_t* response_size);

// Message serialization/deserialization
char* rpc_serialize_message(const RPCMessage* message, const char* data_json, RPCFormat format, size_t* output_size);
char* rpc_deserialize_message(const RPCMessage* message, const char* data, size_t data_size, RPCFormat format);

// Thrift-specific operations
bool rpc_thrift_init(void);
void rpc_thrift_cleanup(void);
char* rpc_thrift_compile_idl(const char* thrift_file, const char* output_dir, const char* language);
void* rpc_thrift_create_client(const char* host, int port, const char* service_name);
void rpc_thrift_destroy_client(void* client);

// Protobuf-specific operations  
bool rpc_protobuf_init(void);
void rpc_protobuf_cleanup(void);
char* rpc_protobuf_compile_proto(const char* proto_file, const char* output_dir, const char* language);
void* rpc_protobuf_create_client(const char* host, int port, const char* service_name);
void rpc_protobuf_destroy_client(void* client);

// Utility functions
const char* rpc_get_last_error(void);
void rpc_set_log_level(int level); // 0=ERROR, 1=WARN, 2=INFO, 3=DEBUG
bool rpc_validate_endpoint(const char* endpoint);
char* rpc_generate_client_stub(const char* service_definition, RPCProtocol protocol);
char* rpc_generate_server_stub(const char* service_definition, RPCProtocol protocol);

// Configuration helpers
RPCClientConfig* rpc_create_default_client_config(void);
RPCServerConfig* rpc_create_default_server_config(void);
void rpc_free_config(void* config);

// Service discovery
bool rpc_register_service_discovery(const char* registry_endpoint);
char** rpc_discover_services(const char* service_pattern, int* count);
char* rpc_resolve_service_endpoint(const char* service_name);

// Health checking
bool rpc_health_check(const char* endpoint);
typedef struct {
    char service_name[MAX_SERVICE_NAME_LENGTH];
    bool is_healthy;
    int response_time_ms;
    char last_error[MAX_ERROR_LENGTH];
} RPCHealthStatus;
RPCHealthStatus* rpc_get_health_status(const char* endpoint);

// Load balancing
typedef enum {
    RPC_LB_ROUND_ROBIN = 0,
    RPC_LB_RANDOM,
    RPC_LB_LEAST_CONNECTIONS,
    RPC_LB_WEIGHTED_ROUND_ROBIN
} RPCLoadBalanceStrategy;

bool rpc_configure_load_balancer(RPCLoadBalanceStrategy strategy, const char** endpoints, int endpoint_count);
char* rpc_get_next_endpoint(const char* service_name);

// Metrics and monitoring
typedef struct {
    uint64_t total_requests;
    uint64_t successful_requests;
    uint64_t failed_requests;
    double avg_response_time_ms;
    double p95_response_time_ms;
    double p99_response_time_ms;
} RPCMetrics;

RPCMetrics* rpc_get_metrics(const char* service_name);
void rpc_reset_metrics(const char* service_name);

// Middleware support
typedef char* (*RPCMiddlewareFunc)(const char* request, size_t request_size, size_t* response_size, void* next);
bool rpc_add_middleware(RPCServer* server, RPCMiddlewareFunc middleware);

// Connection pooling
typedef struct RPCConnectionPool RPCConnectionPool;
RPCConnectionPool* rpc_connection_pool_create(const char* endpoint, int max_connections);
void rpc_connection_pool_destroy(RPCConnectionPool* pool);
RPCClient* rpc_connection_pool_get_client(RPCConnectionPool* pool);
void rpc_connection_pool_return_client(RPCConnectionPool* pool, RPCClient* client);

#ifdef __cplusplus
}
#endif

// Configuration helper functions
bool rpc_client_config_set_endpoint(RPCClientConfig* config, const char* endpoint);
bool rpc_client_config_set_protocol(RPCClientConfig* config, int protocol);
bool rpc_client_config_set_timeout(RPCClientConfig* config, int timeout_ms);
bool rpc_server_config_set_port(RPCServerConfig* config, int port);
bool rpc_server_config_set_protocol(RPCServerConfig* config, int protocol);
const char* rpc_get_version(void);

#endif // RPC_UTILS_H