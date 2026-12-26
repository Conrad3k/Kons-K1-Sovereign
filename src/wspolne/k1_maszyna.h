/* K1 — is this computer a virtual machine? CPUID 1, ECX bit 31: no real processor sets it, every hypervisor does. An
 * instruction, not a system call: the same in every cage. Only for words on the screen (where virtualization is switched
 * on), never for a decision about safety. */
#ifndef K1_MASZYNA_H
#define K1_MASZYNA_H

#include <cpuid.h>

static inline int k1_maszyna_wirtualna(void)
{
    unsigned a, b, c, d;
    return __get_cpuid(1, &a, &b, &c, &d) && (c >> 31) != 0;
}

#endif
