/*
  drop_rights_windows.c -- limit process capabilities on Windows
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

#include <windows.h>

typedef BOOL(WINAPI *get_policy_t)(HANDLE, PROCESS_MITIGATION_POLICY, PVOID, SIZE_T);
typedef BOOL(WINAPI *set_policy_t)(PROCESS_MITIGATION_POLICY, PVOID, SIZE_T);

void drop_rights(unsigned int flags) {
    /* The same process restrictions apply to readers and writers. */
    (void)flags;
#ifndef DROP_RIGHTS_SANITIZED
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    get_policy_t get_policy;
    set_policy_t set_policy;
    HANDLE process = GetCurrentProcess();
    PROCESS_MITIGATION_CHILD_PROCESS_POLICY child;
    PROCESS_MITIGATION_DYNAMIC_CODE_POLICY code;
    PROCESS_MITIGATION_EXTENSION_POINT_DISABLE_POLICY extensions;
    PROCESS_MITIGATION_IMAGE_LOAD_POLICY image;

    /* Resolve at runtime so the tools still load on pre-Windows 8 systems. */
    if (kernel == NULL) {
        return;
    }
    get_policy = (get_policy_t)(void (*)(void))GetProcAddress(kernel, "GetProcessMitigationPolicy");
    set_policy = (set_policy_t)(void (*)(void))GetProcAddress(kernel, "SetProcessMitigationPolicy");
    if (get_policy == NULL || set_policy == NULL) {
        return;
    }

    /* Preserve existing restrictions and try each policy independently.
       A system may support only a subset of these policies. */
    if (get_policy(process, ProcessChildProcessPolicy, &child, sizeof(child))) {
        child.NoChildProcessCreation = 1;
        (void)set_policy(ProcessChildProcessPolicy, &child, sizeof(child));
    }
    if (get_policy(process, ProcessExtensionPointDisablePolicy, &extensions, sizeof(extensions))) {
        extensions.DisableExtensionPoints = 1;
        (void)set_policy(ProcessExtensionPointDisablePolicy, &extensions, sizeof(extensions));
    }
    if (get_policy(process, ProcessImageLoadPolicy, &image, sizeof(image))) {
        image.NoRemoteImages = 1;
        image.NoLowMandatoryLabelImages = 1;
        (void)set_policy(ProcessImageLoadPolicy, &image, sizeof(image));
    }
    if (get_policy(process, ProcessDynamicCodePolicy, &code, sizeof(code))) {
        code.ProhibitDynamicCode = 1;
        (void)set_policy(ProcessDynamicCodePolicy, &code, sizeof(code));
    }
#endif
}
