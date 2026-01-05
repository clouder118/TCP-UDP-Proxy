#include "moduleC/moduleC.h"
#include <cstring>

int main() {
    const char* data =
        "GET / HTTP/1.1\r\n"
        "Host: example.com\r\n\r\n";

    moduleC_handle_request(1, data, strlen(data));
    return 0;
}
