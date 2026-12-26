/*
  drop_rights_seccomp.c -- give up rights using seccomp-bpf on Linux
  Copyright (C) 2026 Dieter Baron and Thomas Klausner

  This file is part of libzip, a library to manipulate ZIP archives.
  The authors can be contacted at <info@libzip.org>

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:
  1. Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.
  2. Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in
     the documentation and/or other materials provided with the
     distribution.
  3. The names of the authors may not be used to endorse or promote
     products derived from this software without specific prior
     written permission.

  THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS
  OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
  WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
  ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY
  DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
  GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
  IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
  OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
  IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include "drop_rights.h"

#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* syscall() */
#endif

#include "config.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <stddef.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "zip.h"

#if defined(__x86_64__) && defined(AUDIT_ARCH_X86_64)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_X86_64
#elif defined(__i386__) && defined(AUDIT_ARCH_I386)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_I386
#elif defined(__aarch64__) && defined(AUDIT_ARCH_AARCH64)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_AARCH64
#elif defined(__arm__)
#if defined(WORDS_BIGENDIAN) && defined(AUDIT_ARCH_ARMEB)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_ARMEB
#elif !defined(WORDS_BIGENDIAN) && defined(AUDIT_ARCH_ARM)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_ARM
#endif
#elif defined(__riscv) && defined(__riscv_xlen) && (__riscv_xlen == 64) && defined(AUDIT_ARCH_RISCV64)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_RISCV64
#elif defined(__powerpc64__) && !defined(WORDS_BIGENDIAN) && defined(AUDIT_ARCH_PPC64LE)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_PPC64LE
#elif defined(__s390x__) && defined(AUDIT_ARCH_S390X)
#define SECCOMP_AUDIT_ARCH AUDIT_ARCH_S390X
#endif

#ifdef SECCOMP_AUDIT_ARCH

#define SECCOMP_MAX_INSNS 256
#define SECCOMP_EPERM_ACTION (SECCOMP_RET_ERRNO | (EPERM & SECCOMP_RET_DATA))

#ifdef WORDS_BIGENDIAN
#define SECCOMP_ARG_LO_OFFSET(idx) ((zip_uint32_t)(offsetof(struct seccomp_data, args) + (idx) * sizeof(zip_uint64_t) + sizeof(zip_uint32_t)))
#else
#define SECCOMP_ARG_LO_OFFSET(idx) ((zip_uint32_t)(offsetof(struct seccomp_data, args) + (idx) * sizeof(zip_uint64_t)))
#endif

struct bpf_builder {
    struct sock_filter insns[SECCOMP_MAX_INSNS];
    size_t len;
    int overflow;
};

static void bpf_emit_stmt(struct bpf_builder *b, zip_uint16_t code, zip_uint32_t k) {
    if (b->len < SECCOMP_MAX_INSNS) {
        b->insns[b->len].code = code;
        b->insns[b->len].jt = 0;
        b->insns[b->len].jf = 0;
        b->insns[b->len].k = k;
        b->len++;
    }
    else {
        b->overflow = 1;
    }
}

static void bpf_emit_jump(struct bpf_builder *b, zip_uint16_t code, zip_uint32_t k, zip_uint8_t jt, zip_uint8_t jf) {
    if (b->len < SECCOMP_MAX_INSNS) {
        b->insns[b->len].code = code;
        b->insns[b->len].jt = jt;
        b->insns[b->len].jf = jf;
        b->insns[b->len].k = k;
        b->len++;
    }
    else {
        b->overflow = 1;
    }
}

static void bpf_deny_syscall(struct bpf_builder *b, zip_uint32_t nr) {
    bpf_emit_jump(b, BPF_JMP | BPF_JEQ | BPF_K, nr, 0, 1);
    bpf_emit_stmt(b, BPF_RET | BPF_K, SECCOMP_EPERM_ACTION);
}

#if defined(__NR_openat) || defined(__NR_open)
/*
  Deny open/openat when any write, create, truncate, or append flag is set.
  O_TMPFILE is intentionally omitted from the bitmask because it includes
  O_DIRECTORY on Linux; open(2) requires O_WRONLY or O_RDWR with O_TMPFILE,
  so it is already caught here without blocking read-only opendir().
*/
static void bpf_deny_open_write(struct bpf_builder *b, zip_uint32_t nr, size_t flags_arg_idx) {
    zip_uint32_t write_flags = (zip_uint32_t)(O_WRONLY | O_RDWR | O_CREAT | O_TRUNC | O_APPEND);

    bpf_emit_jump(b, BPF_JMP | BPF_JEQ | BPF_K, nr, 0, 4);
    bpf_emit_stmt(b, BPF_LD | BPF_W | BPF_ABS, SECCOMP_ARG_LO_OFFSET(flags_arg_idx));
    bpf_emit_jump(b, BPF_JMP | BPF_JSET | BPF_K, write_flags, 0, 1);
    bpf_emit_stmt(b, BPF_RET | BPF_K, SECCOMP_EPERM_ACTION);
    bpf_emit_stmt(b, BPF_RET | BPF_K, SECCOMP_RET_ALLOW);
}
#endif

static void build_seccomp_filter(struct bpf_builder *b, unsigned int flags) {
    memset(b, 0, sizeof(*b));

    /* Enforce native syscall ABI to prevent compat-ABI (e.g. int 0x80) bypasses. */
    bpf_emit_stmt(b, BPF_LD | BPF_W | BPF_ABS, (zip_uint32_t)offsetof(struct seccomp_data, arch));
    bpf_emit_jump(b, BPF_JMP | BPF_JEQ | BPF_K, SECCOMP_AUDIT_ARCH, 1, 0);
    bpf_emit_stmt(b, BPF_RET | BPF_K, SECCOMP_EPERM_ACTION);

    /* Load syscall number into accumulator for all subsequent comparisons. */
    bpf_emit_stmt(b, BPF_LD | BPF_W | BPF_ABS, (zip_uint32_t)offsetof(struct seccomp_data, nr));

#if defined(__x86_64__)
    /* Reject x32 ABI syscalls (__X32_SYSCALL_BIT = 0x40000000). */
    bpf_emit_jump(b, BPF_JMP | BPF_JGE | BPF_K, 0x40000000U, 0, 1);
    bpf_emit_stmt(b, BPF_RET | BPF_K, SECCOMP_EPERM_ACTION);
#endif

    /* Program execution and process creation. */
#ifdef __NR_execve
    bpf_deny_syscall(b, __NR_execve);
#endif
#ifdef __NR_execveat
    bpf_deny_syscall(b, __NR_execveat);
#endif
#ifdef __NR_fork
    bpf_deny_syscall(b, __NR_fork);
#endif
#ifdef __NR_vfork
    bpf_deny_syscall(b, __NR_vfork);
#endif
#ifdef __NR_clone
    bpf_deny_syscall(b, __NR_clone);
#endif
#ifdef __NR_clone3
    bpf_deny_syscall(b, __NR_clone3);
#endif

    /* Networking and socket operations. */
#ifdef __NR_socket
    bpf_deny_syscall(b, __NR_socket);
#endif
#ifdef __NR_socketpair
    bpf_deny_syscall(b, __NR_socketpair);
#endif
#ifdef __NR_connect
    bpf_deny_syscall(b, __NR_connect);
#endif
#ifdef __NR_bind
    bpf_deny_syscall(b, __NR_bind);
#endif
#ifdef __NR_listen
    bpf_deny_syscall(b, __NR_listen);
#endif
#ifdef __NR_accept
    bpf_deny_syscall(b, __NR_accept);
#endif
#ifdef __NR_accept4
    bpf_deny_syscall(b, __NR_accept4);
#endif
#ifdef __NR_sendto
    bpf_deny_syscall(b, __NR_sendto);
#endif
#ifdef __NR_recvfrom
    bpf_deny_syscall(b, __NR_recvfrom);
#endif
#ifdef __NR_sendmsg
    bpf_deny_syscall(b, __NR_sendmsg);
#endif
#ifdef __NR_recvmsg
    bpf_deny_syscall(b, __NR_recvmsg);
#endif
#ifdef __NR_sendmmsg
    bpf_deny_syscall(b, __NR_sendmmsg);
#endif
#ifdef __NR_recvmmsg
    bpf_deny_syscall(b, __NR_recvmmsg);
#endif
#ifdef __NR_socketcall
    bpf_deny_syscall(b, __NR_socketcall);
#endif

    /* Special filesystem nodes, directories, and symbolic links. */
#ifdef __NR_mknod
    bpf_deny_syscall(b, __NR_mknod);
#endif
#ifdef __NR_mknodat
    bpf_deny_syscall(b, __NR_mknodat);
#endif
#ifdef __NR_symlink
    bpf_deny_syscall(b, __NR_symlink);
#endif
#ifdef __NR_symlinkat
    bpf_deny_syscall(b, __NR_symlinkat);
#endif
#ifdef __NR_mkdir
    bpf_deny_syscall(b, __NR_mkdir);
#endif
#ifdef __NR_mkdirat
    bpf_deny_syscall(b, __NR_mkdirat);
#endif
#ifdef __NR_rmdir
    bpf_deny_syscall(b, __NR_rmdir);
#endif

    /* Debugging, cross-process memory access, kernel interfaces, and namespaces. */
#ifdef __NR_ptrace
    bpf_deny_syscall(b, __NR_ptrace);
#endif
#ifdef __NR_process_vm_readv
    bpf_deny_syscall(b, __NR_process_vm_readv);
#endif
#ifdef __NR_process_vm_writev
    bpf_deny_syscall(b, __NR_process_vm_writev);
#endif
#ifdef __NR_memfd_create
    bpf_deny_syscall(b, __NR_memfd_create);
#endif
#ifdef __NR_io_uring_setup
    bpf_deny_syscall(b, __NR_io_uring_setup);
#endif
#ifdef __NR_io_uring_enter
    bpf_deny_syscall(b, __NR_io_uring_enter);
#endif
#ifdef __NR_io_uring_register
    bpf_deny_syscall(b, __NR_io_uring_register);
#endif
#ifdef __NR_userfaultfd
    bpf_deny_syscall(b, __NR_userfaultfd);
#endif
#ifdef __NR_bpf
    bpf_deny_syscall(b, __NR_bpf);
#endif
#ifdef __NR_perf_event_open
    bpf_deny_syscall(b, __NR_perf_event_open);
#endif
#ifdef __NR_mount
    bpf_deny_syscall(b, __NR_mount);
#endif
#ifdef __NR_umount2
    bpf_deny_syscall(b, __NR_umount2);
#endif
#ifdef __NR_umount
    bpf_deny_syscall(b, __NR_umount);
#endif
#ifdef __NR_pivot_root
    bpf_deny_syscall(b, __NR_pivot_root);
#endif
#ifdef __NR_chroot
    bpf_deny_syscall(b, __NR_chroot);
#endif
#ifdef __NR_unshare
    bpf_deny_syscall(b, __NR_unshare);
#endif
#ifdef __NR_setns
    bpf_deny_syscall(b, __NR_setns);
#endif
#ifdef __NR_init_module
    bpf_deny_syscall(b, __NR_init_module);
#endif
#ifdef __NR_finit_module
    bpf_deny_syscall(b, __NR_finit_module);
#endif
#ifdef __NR_delete_module
    bpf_deny_syscall(b, __NR_delete_module);
#endif
#ifdef __NR_kexec_load
    bpf_deny_syscall(b, __NR_kexec_load);
#endif
#ifdef __NR_kexec_file_load
    bpf_deny_syscall(b, __NR_kexec_file_load);
#endif
#ifdef __NR_add_key
    bpf_deny_syscall(b, __NR_add_key);
#endif
#ifdef __NR_request_key
    bpf_deny_syscall(b, __NR_request_key);
#endif
#ifdef __NR_keyctl
    bpf_deny_syscall(b, __NR_keyctl);
#endif
#ifdef __NR_open_by_handle_at
    bpf_deny_syscall(b, __NR_open_by_handle_at);
#endif

    /* Deny filesystem modifications when write access was not requested. */
    if ((flags & DROP_RIGHTS_ALLOW_WRITE) == 0) {
#ifdef __NR_openat
        bpf_deny_open_write(b, __NR_openat, 2);
#endif
#ifdef __NR_open
        bpf_deny_open_write(b, __NR_open, 1);
#endif
#ifdef __NR_openat2
        bpf_deny_syscall(b, __NR_openat2);
#endif
#ifdef __NR_creat
        bpf_deny_syscall(b, __NR_creat);
#endif
#ifdef __NR_unlink
        bpf_deny_syscall(b, __NR_unlink);
#endif
#ifdef __NR_unlinkat
        bpf_deny_syscall(b, __NR_unlinkat);
#endif
#ifdef __NR_rename
        bpf_deny_syscall(b, __NR_rename);
#endif
#ifdef __NR_renameat
        bpf_deny_syscall(b, __NR_renameat);
#endif
#ifdef __NR_renameat2
        bpf_deny_syscall(b, __NR_renameat2);
#endif
#ifdef __NR_link
        bpf_deny_syscall(b, __NR_link);
#endif
#ifdef __NR_linkat
        bpf_deny_syscall(b, __NR_linkat);
#endif
#ifdef __NR_truncate
        bpf_deny_syscall(b, __NR_truncate);
#endif
#ifdef __NR_truncate64
        bpf_deny_syscall(b, __NR_truncate64);
#endif
#ifdef __NR_ftruncate
        bpf_deny_syscall(b, __NR_ftruncate);
#endif
#ifdef __NR_ftruncate64
        bpf_deny_syscall(b, __NR_ftruncate64);
#endif
#ifdef __NR_chmod
        bpf_deny_syscall(b, __NR_chmod);
#endif
#ifdef __NR_fchmod
        bpf_deny_syscall(b, __NR_fchmod);
#endif
#ifdef __NR_fchmodat
        bpf_deny_syscall(b, __NR_fchmodat);
#endif
#ifdef __NR_fchmodat2
        bpf_deny_syscall(b, __NR_fchmodat2);
#endif
#ifdef __NR_chown
        bpf_deny_syscall(b, __NR_chown);
#endif
#ifdef __NR_chown32
        bpf_deny_syscall(b, __NR_chown32);
#endif
#ifdef __NR_fchown
        bpf_deny_syscall(b, __NR_fchown);
#endif
#ifdef __NR_fchown32
        bpf_deny_syscall(b, __NR_fchown32);
#endif
#ifdef __NR_lchown
        bpf_deny_syscall(b, __NR_lchown);
#endif
#ifdef __NR_lchown32
        bpf_deny_syscall(b, __NR_lchown32);
#endif
#ifdef __NR_fchownat
        bpf_deny_syscall(b, __NR_fchownat);
#endif
#ifdef __NR_setxattr
        bpf_deny_syscall(b, __NR_setxattr);
#endif
#ifdef __NR_lsetxattr
        bpf_deny_syscall(b, __NR_lsetxattr);
#endif
#ifdef __NR_fsetxattr
        bpf_deny_syscall(b, __NR_fsetxattr);
#endif
#ifdef __NR_removexattr
        bpf_deny_syscall(b, __NR_removexattr);
#endif
#ifdef __NR_lremovexattr
        bpf_deny_syscall(b, __NR_lremovexattr);
#endif
#ifdef __NR_fremovexattr
        bpf_deny_syscall(b, __NR_fremovexattr);
#endif
    }

    bpf_emit_stmt(b, BPF_RET | BPF_K, SECCOMP_RET_ALLOW);
}

void drop_rights_seccomp(unsigned int flags) {
    struct bpf_builder b;
    struct sock_fprog prog;

    build_seccomp_filter(&b, flags);
    if (b.overflow || b.len == 0) {
        return;
    }

    prog.len = (unsigned short)b.len;
    prog.filter = b.insns;

    if (prctl(PR_SET_NO_NEW_PRIVS, 1L, 0L, 0L, 0L) == 0) {
        (void)syscall(SYS_seccomp, SECCOMP_SET_MODE_FILTER, 0U, &prog);
    }
}

#else /* !SECCOMP_AUDIT_ARCH */

void drop_rights_seccomp(unsigned int flags) {
    (void)flags;
}

#endif /* SECCOMP_AUDIT_ARCH */
