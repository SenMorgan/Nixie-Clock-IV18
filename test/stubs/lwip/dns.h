#pragma once

// An IP literal or a cached name: answered at once.

#include <stdint.h>

typedef uint32_t ip_addr_t;
typedef int err_t;
enum { ERR_OK = 0, ERR_INPROGRESS = -5 };
typedef void (*dns_found_callback)(const char*, const ip_addr_t*, void*);

inline err_t dns_gethostbyname(const char*, ip_addr_t* address, dns_found_callback, void*) {
    *address = 1;
    return ERR_OK;
}
