# RPC Utils Library

A comprehensive RPC (Remote Procedure Call) library supporting Thrift and Protocol Buffers for the Kuyil programming language.

## Features

### Supported Protocols
- **Apache Thrift** - Binary and compact protocols
- **Protocol Buffers** - Binary serialization with gRPC support
- **JSON-RPC 2.0** - Human-readable JSON-based RPC
- **gRPC** - Google's high-performance RPC framework

### Supported Transports
- **TCP** - Reliable stream-based transport
- **HTTP/HTTPS** - Web-based transport with REST-like interface
- **UDP** - Fast datagram-based transport
- **WebSocket** - Real-time bidirectional communication

### Core Capabilities
- **Dynamic Code Generation** - Generate client/server stubs from IDL files
- **Runtime Compilation** - Compile generated code to shared libraries (.so)
- **Dynamic Loading** - Load and invoke methods from compiled libraries
- **Protocol Abstraction** - Unified API across different RPC protocols
- **Connection Pooling** - Efficient connection management
- **Load Balancing** - Multiple load balancing strategies
- **Health Checking** - Service health monitoring
- **Metrics & Monitoring** - Performance tracking and statistics

## Quick Start

### 1. Define Service (Thrift Example)

```thrift
// calculator.thrift
service Calculator {
    i32 add(1: i32 a, 2: i32 b)
    i32 subtract(1: i32 a, 2: i32 b)
    double divide(1: double a, 2: double b)
    i32 multiply(1: i32 a, 2: i32 b)
}
```

### 2. Define Service (Protobuf Example)

```proto
// calculator.proto
syntax = "proto3";

service Calculator {
    rpc Add(AddRequest) returns (AddResponse);
    rpc Subtract(SubtractRequest) returns (SubtractResponse);
    rpc Divide(DivideRequest) returns (DivideResponse);
    rpc Multiply(MultiplyRequest) returns (MultiplyResponse);
}

message AddRequest {
    int32 a = 1;
    int32 b = 2;
}

message AddResponse {
    int32 result = 1;
}

// ... other message definitions
```

### 3. Generate and Compile Code

```c
#include "rpc_utils.h"

// Create code generator
RPCCodeGenOptions options = {
    .protocol = RPC_PROTOCOL_THRIFT,
    .output_dir = "./generated",
    .package_name = "calculator",
    .generate_client = true,
    .generate_server = true,
    .language = "c"
};

RPCCodeGenerator* generator = rpc_codegen_create(&options);

// Parse IDL and generate code
rpc_codegen_parse_thrift(generator, "calculator.thrift");
rpc_codegen_generate_code(generator);

// Compile to shared library
char* so_file = rpc_codegen_compile_to_so(generator, "./calculator_rpc.so");

rpc_codegen_destroy(generator);
```

### 4. Create RPC Server

```c
// Create server configuration
RPCServerConfig* config = rpc_create_default_server_config();
config->port = 9090;
config->protocol = RPC_PROTOCOL_THRIFT;
config->worker_threads = 8;

// Create and start server
RPCServer* server = rpc_server_create(config);

// Register method handlers
rpc_server_register_method(server, "Calculator", "add", handle_add);
rpc_server_register_method(server, "Calculator", "subtract", handle_subtract);

// Start server
if (rpc_server_start(server)) {
    printf("RPC Server running on port %d\n", config->port);
}
```

### 5. Create RPC Client

```c
// Create client configuration
RPCClientConfig* config = rpc_create_default_client_config();
strcpy(config->endpoint, "tcp://localhost:9090");
config->protocol = RPC_PROTOCOL_THRIFT;

// Create and connect client
RPCClient* client = rpc_client_create(config);
rpc_client_connect(client);

// Call remote method
const char* request = "{\"a\": 10, \"b\": 5}";
size_t response_size;
char* response = rpc_client_call_method(client, "Calculator", "add", 
                                       request, strlen(request), &response_size);

printf("Result: %s\n", response);
free(response);
```

### 6. Dynamic Library Usage

```c
// Load generated library
void* lib_handle = rpc_load_generated_library("./calculator_rpc.so");

// Invoke method dynamically
const char* args = "{\"a\": 15, \"b\": 3}";
size_t result_size;
char* result = rpc_invoke_method(lib_handle, "Calculator_multiply", args, &result_size);

printf("Dynamic call result: %s\n", result);
free(result);

rpc_unload_library(lib_handle);
```

## Advanced Features

### Connection Pooling

```c
// Create connection pool
RPCConnectionPool* pool = rpc_connection_pool_create("tcp://localhost:9090", 10);

// Get client from pool
RPCClient* client = rpc_connection_pool_get_client(pool);

// Use client...

// Return client to pool
rpc_connection_pool_return_client(pool, client);
```

### Load Balancing

```c
const char* endpoints[] = {
    "tcp://server1:9090",
    "tcp://server2:9090", 
    "tcp://server3:9090"
};

rpc_configure_load_balancer(RPC_LB_ROUND_ROBIN, endpoints, 3);
char* endpoint = rpc_get_next_endpoint("Calculator");
```

### Health Monitoring

```c
// Check service health
bool healthy = rpc_health_check("tcp://localhost:9090");

// Get detailed health status
RPCHealthStatus* status = rpc_get_health_status("tcp://localhost:9090");
printf("Service: %s, Healthy: %s, Response Time: %dms\n",
       status->service_name, 
       status->is_healthy ? "Yes" : "No",
       status->response_time_ms);
```

### Metrics

```c
// Get service metrics
RPCMetrics* metrics = rpc_get_metrics("Calculator");
printf("Total Requests: %lu\n", metrics->total_requests);
printf("Success Rate: %.2f%%\n", 
       (double)metrics->successful_requests / metrics->total_requests * 100);
printf("Avg Response Time: %.2fms\n", metrics->avg_response_time_ms);
```

## Kuyil Integration

The RPC library integrates seamlessly with Kuyil through the shared library system:

```kuyil
// Load RPC library
load_library("rpc")

// Create client config
let config = rpc_create_default_client_config()
rpc_client_config_set_endpoint(config, "tcp://localhost:9090")

// Create and connect client
let client = rpc_client_create(config)
rpc_client_connect(client)

// Call remote method
let request = '{"a": 10, "b": 5}'
let response = rpc_client_call_method(client, "Calculator", "add", request)
print("Result:", response)

// Cleanup
rpc_client_destroy(client)
```

## Error Handling

```c
// Check for errors
const char* error = rpc_get_last_error();
if (error && strlen(error) > 0) {
    fprintf(stderr, "RPC Error: %s\n", error);
}

// Set log level for debugging
rpc_set_log_level(3); // 0=ERROR, 1=WARN, 2=INFO, 3=DEBUG
```

## Compilation

```bash
# Compile the RPC library
gcc -shared -fPIC -O2 -o librpc_utils.so rpc_utils.c -lpthread -ldl

# Link with your application
gcc -o my_rpc_app main.c -L. -lrpc_utils -lpthread -ldl
```

## Dependencies

### Required
- **pthread** - Threading support
- **dl** - Dynamic loading support

### Optional (for full functionality)
- **Apache Thrift** - For Thrift protocol support
- **Protocol Buffers** - For Protobuf protocol support
- **libcurl** - For HTTP transport
- **openssl** - For encryption support
- **zlib** - For compression support

## Examples

See the `examples/` directory for complete working examples:
- `simple_calculator/` - Basic Thrift-based calculator service
- `chat_service/` - Real-time chat using WebSocket transport
- `file_service/` - File transfer with compression and encryption
- `microservices/` - Multi-service architecture with load balancing

## License

MIT License - see LICENSE file for details.

## Contributing

1. Fork the repository
2. Create feature branch (`git checkout -b feature/amazing-feature`)
3. Commit changes (`git commit -m 'Add amazing feature'`)
4. Push to branch (`git push origin feature/amazing-feature`)
5. Open Pull Request

## Support

- Documentation: See `docs/` directory
- Issues: GitHub Issues
- Discussions: GitHub Discussions
- Email: support@kuyil-lang.org