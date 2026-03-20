/*
 * arch.h - Architecture-specific definitions for vdboot
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Supported architectures:
 *   - x86_64       (Intel/AMD 64-bit)
 *   - aarch64      (ARM 64-bit, ARMv8-A)
 *   - riscv64      (RISC-V 64-bit, RV64GC)
 *   - loongarch64  (LoongArch 64-bit)
 *   - mips64el     (MIPS 64-bit little-endian, experimental)
 */

#ifndef _VDBOOT_ARCH_H_
#define _VDBOOT_ARCH_H_

/* ──────────────────────────────────────────────
 * Architecture detection
 *
 * VD_ARCH_* macros are defined by the Makefile via -DVD_ARCH_XXX.
 * We also detect from compiler built-in macros as a fallback.
 * ────────────────────────────────────────────── */

#if defined(VD_ARCH_X86_64) || defined(__x86_64__) || defined(_M_X64)
    #ifndef VD_ARCH_X86_64
        #define VD_ARCH_X86_64
    #endif
    #define VD_ARCH_NAME        "x86_64"
    #define VD_ARCH_NAME_W      L"x86_64"
    #define VD_ARCH_BITS        64
    #define VD_ARCH_ENDIAN_LE   1

#elif defined(VD_ARCH_AARCH64) || defined(__aarch64__) || defined(_M_ARM64)
    #ifndef VD_ARCH_AARCH64
        #define VD_ARCH_AARCH64
    #endif
    #define VD_ARCH_NAME        "aarch64"
    #define VD_ARCH_NAME_W      L"aarch64"
    #define VD_ARCH_BITS        64
    #define VD_ARCH_ENDIAN_LE   1

#elif defined(VD_ARCH_RISCV64) || defined(__riscv) && (__riscv_xlen == 64)
    #ifndef VD_ARCH_RISCV64
        #define VD_ARCH_RISCV64
    #endif
    #define VD_ARCH_NAME        "riscv64"
    #define VD_ARCH_NAME_W      L"riscv64"
    #define VD_ARCH_BITS        64
    #define VD_ARCH_ENDIAN_LE   1

#elif defined(VD_ARCH_LOONGARCH64) || defined(__loongarch64)
    #ifndef VD_ARCH_LOONGARCH64
        #define VD_ARCH_LOONGARCH64
    #endif
    #define VD_ARCH_NAME        "loongarch64"
    #define VD_ARCH_NAME_W      L"loongarch64"
    #define VD_ARCH_BITS        64
    #define VD_ARCH_ENDIAN_LE   1

#elif defined(VD_ARCH_MIPS64EL) || (defined(__mips64) && defined(__MIPSEL__))
    #ifndef VD_ARCH_MIPS64EL
        #define VD_ARCH_MIPS64EL
    #endif
    #define VD_ARCH_NAME        "mips64el"
    #define VD_ARCH_NAME_W      L"mips64el"
    #define VD_ARCH_BITS        64
    #define VD_ARCH_ENDIAN_LE   1

#else
    #error "Unsupported architecture. Supported: x86_64, aarch64, riscv64, loongarch64, mips64el"
#endif

/* ──────────────────────────────────────────────
 * EFI calling convention wrappers
 *
 * On x86_64, gnu-efi uses uefi_call_wrapper() to translate from
 * the System V ABI to the Microsoft x64 ABI used by UEFI.
 * On other architectures, the UEFI ABI matches the platform ABI,
 * so the wrapper is effectively a no-op (but still needed for
 * compatibility with gnu-efi headers).
 * ────────────────────────────────────────────── */

/* ──────────────────────────────────────────────
 * Memory barrier primitives (architecture-specific)
 * ────────────────────────────────────────────── */

#if defined(VD_ARCH_X86_64)
    #define vd_memory_barrier()     __asm__ volatile("mfence" ::: "memory")
    #define vd_read_barrier()       __asm__ volatile("lfence" ::: "memory")
    #define vd_write_barrier()      __asm__ volatile("sfence" ::: "memory")

#elif defined(VD_ARCH_AARCH64)
    #define vd_memory_barrier()     __asm__ volatile("dsb sy" ::: "memory")
    #define vd_read_barrier()       __asm__ volatile("dsb ld" ::: "memory")
    #define vd_write_barrier()      __asm__ volatile("dsb st" ::: "memory")

#elif defined(VD_ARCH_RISCV64)
    #define vd_memory_barrier()     __asm__ volatile("fence iorw, iorw" ::: "memory")
    #define vd_read_barrier()       __asm__ volatile("fence ir, ir" ::: "memory")
    #define vd_write_barrier()      __asm__ volatile("fence ow, ow" ::: "memory")

#elif defined(VD_ARCH_LOONGARCH64)
    #define vd_memory_barrier()     __asm__ volatile("dbar 0" ::: "memory")
    #define vd_read_barrier()       __asm__ volatile("dbar 0" ::: "memory")
    #define vd_write_barrier()      __asm__ volatile("dbar 0" ::: "memory")

#elif defined(VD_ARCH_MIPS64EL)
    #define vd_memory_barrier()     __asm__ volatile("sync" ::: "memory")
    #define vd_read_barrier()       __asm__ volatile("sync" ::: "memory")
    #define vd_write_barrier()      __asm__ volatile("sync" ::: "memory")

#endif

/* Compiler barrier (all architectures) */
#define vd_compiler_barrier()       __asm__ volatile("" ::: "memory")

/* ──────────────────────────────────────────────
 * Cache line size hints
 * ────────────────────────────────────────────── */

#if defined(VD_ARCH_X86_64)
    #define VD_CACHE_LINE_SIZE  64
#elif defined(VD_ARCH_AARCH64)
    #define VD_CACHE_LINE_SIZE  64
#elif defined(VD_ARCH_RISCV64)
    #define VD_CACHE_LINE_SIZE  64
#elif defined(VD_ARCH_LOONGARCH64)
    #define VD_CACHE_LINE_SIZE  64
#elif defined(VD_ARCH_MIPS64EL)
    #define VD_CACHE_LINE_SIZE  32
#endif

#endif /* _VDBOOT_ARCH_H_ */
