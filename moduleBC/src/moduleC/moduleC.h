#ifndef MODULEC_H
#define MODULEC_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * ModuleC 对外接口（符合你 main.cpp 调用形式）
 */
void moduleC_handle_request(int client_fd, const char* data, int len);

#ifdef __cplusplus
}
#endif

#endif
