#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <share.h>
#include <wincrypt.h>
#include <vector>
#include <mutex>
#include "OwnedPrivilegeExpiry.h"
int main(){return sizeof(owned_privilege_expiry::EngineString)==16?0:1;}
