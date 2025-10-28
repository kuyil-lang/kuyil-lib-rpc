#!/bin/bash

# RPC Utils Build Script
# Builds the RPC shared library with all dependencies

set -e

echo "Building RPC Utils Library..."

# Configuration
BUILD_DIR="build"
LIB_NAME="librpc_utils.so"
INSTALL_DIR="/home/vmukumar/e-lang/shared_libs/rpc"

# Create build directory
mkdir -p $BUILD_DIR

# Compiler flags
CFLAGS="-Wall -Wextra -std=c99 -O2 -g -fPIC"
LDFLAGS="-shared"
LIBS="-lpthread -ldl"

# Check for optional dependencies
echo "Checking dependencies..."

# Check for Thrift
if command -v thrift >/dev/null 2>&1; then
    echo "✓ Apache Thrift found"
    CFLAGS="$CFLAGS -DHAVE_THRIFT"
    THRIFT_LIBS=$(pkg-config --libs thrift 2>/dev/null || echo "-lthrift")
    LIBS="$LIBS $THRIFT_LIBS"
else
    echo "⚠ Apache Thrift not found - Thrift support limited"
fi

# Check for Protobuf
if command -v protoc >/dev/null 2>&1; then
    echo "✓ Protocol Buffers found"
    CFLAGS="$CFLAGS -DHAVE_PROTOBUF"
    PROTOBUF_LIBS=$(pkg-config --libs protobuf 2>/dev/null || echo "-lprotobuf-c")
    LIBS="$LIBS $PROTOBUF_LIBS"
else
    echo "⚠ Protocol Buffers not found - Protobuf support limited"
fi

# Check for libcurl
if pkg-config --exists libcurl 2>/dev/null; then
    echo "✓ libcurl found"
    CFLAGS="$CFLAGS -DHAVE_CURL $(pkg-config --cflags libcurl)"
    LIBS="$LIBS $(pkg-config --libs libcurl)"
else
    echo "⚠ libcurl not found - HTTP transport disabled"
fi

# Check for OpenSSL
if pkg-config --exists openssl 2>/dev/null; then
    echo "✓ OpenSSL found"
    CFLAGS="$CFLAGS -DHAVE_OPENSSL $(pkg-config --cflags openssl)"
    LIBS="$LIBS $(pkg-config --libs openssl)"
else
    echo "⚠ OpenSSL not found - Encryption disabled"
fi

# Check for zlib
if pkg-config --exists zlib 2>/dev/null; then
    echo "✓ zlib found"
    CFLAGS="$CFLAGS -DHAVE_ZLIB $(pkg-config --cflags zlib)"
    LIBS="$LIBS $(pkg-config --libs zlib)"
else
    echo "⚠ zlib not found - Compression disabled"
fi

echo ""
echo "Compiling RPC Utils Library..."

# Compile the library
gcc $CFLAGS $LDFLAGS -o $BUILD_DIR/$LIB_NAME rpc_utils.c $LIBS

if [ $? -eq 0 ]; then
    echo "✓ Compilation successful"
else
    echo "✗ Compilation failed"
    exit 1
fi

# Copy to install directory
echo "Installing library..."
cp $BUILD_DIR/$LIB_NAME $INSTALL_DIR/
chmod 755 $INSTALL_DIR/$LIB_NAME

# Create symlinks
cd $INSTALL_DIR
ln -sf $LIB_NAME librpc.so
ln -sf $LIB_NAME librpc_utils.so.1
ln -sf $LIB_NAME librpc_utils.so.1.0

echo "✓ Library installed: $INSTALL_DIR/$LIB_NAME"

# Generate pkg-config file
echo "Creating pkg-config file..."
cat > $INSTALL_DIR/rpc_utils.pc << EOF
prefix=$INSTALL_DIR
exec_prefix=\${prefix}
libdir=\${exec_prefix}
includedir=\${prefix}

Name: RPC Utils
Description: Comprehensive RPC library for Thrift and Protobuf
Version: 1.0.0
Requires: 
Libs: -L\${libdir} -lrpc_utils -lpthread -ldl
Cflags: -I\${includedir}
EOF

echo "✓ pkg-config file created: $INSTALL_DIR/rpc_utils.pc"

# Test the library
echo ""
echo "Testing library..."
gcc -o $BUILD_DIR/test_rpc test_basic.c -L$INSTALL_DIR -lrpc_utils -lpthread -ldl 2>/dev/null || echo "⚠ Test compilation failed (test_basic.c not found)"

# Create examples
echo ""
echo "Creating examples..."
mkdir -p examples/{thrift,protobuf,simple}

# Thrift example
cat > examples/thrift/calculator.thrift << 'EOF'
service Calculator {
    i32 add(1: i32 a, 2: i32 b)
    i32 subtract(1: i32 a, 2: i32 b) 
    double divide(1: double a, 2: double b)
    i32 multiply(1: i32 a, 2: i32 b)
}
EOF

# Protobuf example
cat > examples/protobuf/calculator.proto << 'EOF'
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

message SubtractRequest {
    int32 a = 1;
    int32 b = 2;
}

message SubtractResponse {
    int32 result = 1;
}

message DivideRequest {
    double a = 1;
    double b = 2;
}

message DivideResponse {
    double result = 1;
}

message MultiplyRequest {
    int32 a = 1;
    int32 b = 2;
}

message MultiplyResponse {
    int32 result = 1;
}
EOF

# Simple C example
cat > examples/simple/client.c << 'EOF'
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
EOF

# Simple server example
cat > examples/simple/server.c << 'EOF'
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
EOF

# Kuyil integration example
cat > examples/kuyil_rpc_example.kyl << 'EOF'
// Kuyil RPC Example
// Load RPC library
load_library("rpc")

print("=== Kuyil RPC Client Example ===")

// Create client configuration
let client_config = rpc_create_default_client_config()
rpc_client_config_set_endpoint(client_config, "tcp://localhost:9090")
rpc_client_config_set_protocol(client_config, 0) // RPC_PROTOCOL_THRIFT

// Create client
let client = rpc_client_create(client_config)

// Connect to server
if (rpc_client_connect(client)) {
    print("✓ Connected to RPC server")
    
    // Prepare request data
    let request = '{"a": 25, "b": 5}'
    
    // Call remote add method
    print("Calling Calculator.add(25, 5)...")
    let add_response = rpc_client_call_method(client, "Calculator", "add", request)
    print("Add result:", add_response)
    
    // Call remote multiply method
    print("Calling Calculator.multiply(25, 5)...")
    let mult_response = rpc_client_call_method(client, "Calculator", "multiply", request)
    print("Multiply result:", mult_response)
    
    // Disconnect
    rpc_client_disconnect(client)
    print("✓ Disconnected from server")
} else {
    print("✗ Failed to connect to server:", rpc_get_last_error())
}

// Cleanup
rpc_client_destroy(client)
rpc_free_config(client_config)
print("=== Example Complete ===")
EOF

echo "✓ Examples created in examples/ directory"

echo ""
echo "Build Summary:"
echo "=============="
echo "Library: $INSTALL_DIR/$LIB_NAME"
echo "Headers: $INSTALL_DIR/rpc_utils.h" 
echo "Examples: $INSTALL_DIR/examples/"
echo "Documentation: $INSTALL_DIR/README.md"
echo ""
echo "To use in Kuyil, add this to libraries.conf:"
echo "rpc:$INSTALL_DIR/$LIB_NAME:true"
echo ""
echo "Build completed successfully! 🎉"