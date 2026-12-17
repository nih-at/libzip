/*
  win32_temp_file_owner.c -- test updating an archive owned by another account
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

#include <windows.h>
#include <aclapi.h>
#include <sddl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmocka_utilities.h"
#include "zip.h"

static BOOL set_restore_privilege(BOOL enabled) {
    HANDLE token;
    TOKEN_PRIVILEGES privileges;
    BOOL success;
    DWORD error;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        return FALSE;
    }

    if (!LookupPrivilegeValueA(NULL, SE_RESTORE_NAME, &privileges.Privileges[0].Luid)) {
        CloseHandle(token);
        return FALSE;
    }

    privileges.PrivilegeCount = 1;
    privileges.Privileges[0].Attributes = enabled ? SE_PRIVILEGE_ENABLED : 0;
    SetLastError(ERROR_SUCCESS);
    success = AdjustTokenPrivileges(token, FALSE, &privileges, 0, NULL, NULL);
    error = GetLastError();
    CloseHandle(token);

    return success && error == ERROR_SUCCESS;
}

/* Return TRUE if the token owner cannot be determined or is LocalSystem. */
static BOOL token_owner_is_system(void) {
    HANDLE token;
    DWORD size;
    BYTE *buffer;
    PSID system_sid;
    BOOL result;

    token = NULL;
    buffer = NULL;
    system_sid = NULL;
    result = TRUE;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        goto cleanup;
    }

    GetTokenInformation(token, TokenOwner, NULL, 0, &size);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        goto cleanup;
    }

    buffer = (BYTE *)malloc(size);
    if (buffer == NULL || !GetTokenInformation(token, TokenOwner, buffer, size, &size)) {
        goto cleanup;
    }

    if (!ConvertStringSidToSidA("S-1-5-18", &system_sid)) {
        goto cleanup;
    }

    result = EqualSid(((PTOKEN_OWNER)buffer)->Owner, system_sid);

cleanup:
    if (system_sid != NULL) {
        LocalFree(system_sid);
    }
    free(buffer);
    if (token != NULL) {
        CloseHandle(token);
    }

    return result;
}

static BOOL dacl_entries_equal(PACL original, PACL replacement) {
    DWORD index;

    if (original == NULL || replacement == NULL) {
        return original == replacement;
    }
    if (original->AceCount != replacement->AceCount) {
        return FALSE;
    }
    for (index = 0; index < original->AceCount; index++) {
        void *original_ace, *replacement_ace;
        WORD ace_size;
        if (!GetAce(original, index, &original_ace) ||
            !GetAce(replacement, index, &replacement_ace)) {
            return FALSE;
        }
        ace_size = ((PACE_HEADER)original_ace)->AceSize;
        if (ace_size != ((PACE_HEADER)replacement_ace)->AceSize ||
            memcmp(original_ace, replacement_ace, ace_size) != 0) {
            return FALSE;
        }
    }
    return TRUE;
}

static int add_entry(zip_t *archive, const char *name, const char *contents) {
    zip_source_t *source;
    zip_int64_t index;

    source = zip_source_buffer(archive, contents, strlen(contents), 0);
    if (source == NULL) {
        return -1;
    }

    index = zip_file_add(archive, name, source, ZIP_FL_ENC_UTF_8);
    if (index < 0) {
        zip_source_free(source);
        return -1;
    }

    return 0;
}

static void test_update_system_owned_archive(void **state) {
    char temp_directory[MAX_PATH];
    char archive_path[MAX_PATH];
    DWORD temp_directory_length;
    zip_t *archive;
    int error;
    PSID system_sid;
    PSID owner;
    PSECURITY_DESCRIPTOR security_descriptor;
    PSECURITY_DESCRIPTOR original_descriptor;
    PACL original_dacl, replacement_dacl;
    SECURITY_DESCRIPTOR_CONTROL control;
    DWORD revision;
    DWORD security_error;
    HANDLE file;
    const char *failure;

    (void)state;
    archive_path[0] = '\0';
    archive = NULL;
    system_sid = NULL;
    owner = NULL;
    security_descriptor = NULL;
    original_descriptor = NULL;
    original_dacl = NULL;
    replacement_dacl = NULL;
    file = INVALID_HANDLE_VALUE;
    failure = NULL;

    temp_directory_length = GetTempPathA(MAX_PATH, temp_directory);
    if (temp_directory_length == 0 || temp_directory_length >= MAX_PATH) {
        failure = "Could not obtain the temporary directory";
        goto cleanup;
    }

    if (GetTempFileNameA(temp_directory, "zip", 0, archive_path) == 0 ||
        !DeleteFileA(archive_path)) {
        failure = "Could not create a temporary archive path";
        goto cleanup;
    }

    archive = zip_open(archive_path, ZIP_CREATE | ZIP_TRUNCATE, &error);
    if (archive == NULL) {
        failure = "Could not create the initial ZIP archive";
        goto cleanup;
    }

    if (add_entry(archive, "first.txt", "first") < 0 ||
        add_entry(archive, "second.txt", "second") < 0) {
        failure = "Could not add entries to the initial ZIP archive";
        goto cleanup;
    }

    if (zip_close(archive) < 0) {
        failure = "Could not close the initial ZIP archive";
        goto cleanup;
    }
    archive = NULL;

    if (!ConvertStringSidToSidA("S-1-5-18", &system_sid)) {
        failure = "Could not create the LocalSystem SID";
        goto cleanup;
    }

    security_error = GetNamedSecurityInfoA(archive_path, SE_FILE_OBJECT,
                                           DACL_SECURITY_INFORMATION,
                                           NULL, NULL, &original_dacl, NULL, &original_descriptor);
    if (security_error != ERROR_SUCCESS || original_dacl == NULL) {
        failure = "Could not retrieve the initial archive DACL";
        goto cleanup;
    }
    if (!set_restore_privilege(TRUE)) {
        failure = "Could not enable SeRestorePrivilege for setup";
        goto cleanup;
    }
    security_error = SetNamedSecurityInfoA(archive_path, SE_FILE_OBJECT,
                                           OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION |
                                               PROTECTED_DACL_SECURITY_INFORMATION,
                                           system_sid, NULL, original_dacl, NULL);
    if (!set_restore_privilege(FALSE)) {
        failure = "Could not disable SeRestorePrivilege before updating the archive";
        goto cleanup;
    }
    if (security_error != ERROR_SUCCESS) {
        failure = "Could not set the LocalSystem owner and protect the archive DACL";
        goto cleanup;
    }

    LocalFree(original_descriptor);
    original_descriptor = NULL;
    original_dacl = NULL;
    security_error = GetNamedSecurityInfoA(archive_path, SE_FILE_OBJECT,
                                           OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
                                           &owner, NULL, &original_dacl, NULL, &original_descriptor);
    if (security_error != ERROR_SUCCESS || owner == NULL || !EqualSid(owner, system_sid) ||
        original_dacl == NULL || !GetSecurityDescriptorControl(original_descriptor, &control, &revision) ||
        !(control & SE_DACL_PROTECTED)) {
        failure = "Could not verify the LocalSystem owner and protected DACL before replacement";
        goto cleanup;
    }

    archive = zip_open(archive_path, 0, &error);
    if (archive == NULL) {
        failure = "Could not open the LocalSystem-owned ZIP archive";
        goto cleanup;
    }

    if (zip_delete(archive, 0) < 0) {
        failure = "Could not delete an entry from the ZIP archive";
        goto cleanup;
    }

    if (zip_close(archive) < 0) {
        fprintf(stderr, "zip_close: %s (ZIP error %d, system error %d)\n",
                zip_strerror(archive), zip_error_code_zip(zip_get_error(archive)),
                zip_error_code_system(zip_get_error(archive)));
        failure = "zip_close failed when replacing a LocalSystem-owned archive";
        goto cleanup;
    }
    archive = NULL;

    owner = NULL;
    security_error = GetNamedSecurityInfoA(archive_path, SE_FILE_OBJECT,
                                           OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
                                           &owner, NULL, &replacement_dacl, NULL, &security_descriptor);
    if (security_error != ERROR_SUCCESS || owner == NULL) {
        failure = "Could not retrieve the owner of the replacement archive";
        goto cleanup;
    }

    if (EqualSid(owner, system_sid)) {
        failure = "The replacement archive unexpectedly retained the LocalSystem owner";
        goto cleanup;
    }

    if (!GetSecurityDescriptorControl(security_descriptor, &control, &revision) ||
        !(control & SE_DACL_PROTECTED) ||
        !dacl_entries_equal(original_dacl, replacement_dacl)) {
        failure = "The replacement archive did not retain the protected DACL";
        goto cleanup;
    }
    archive = zip_open(archive_path, ZIP_CHECKCONS, &error);
    if (archive == NULL) {
        failure = "The replacement archive is not a valid ZIP archive";
        goto cleanup;
    }

    if (zip_get_num_entries(archive, 0) != 1 ||
        zip_name_locate(archive, "second.txt", 0) < 0) {
        failure = "The replacement archive does not contain the expected entry";
        goto cleanup;
    }
    zip_discard(archive);
    archive = NULL;

    /* Verify that the caller retains read, write, and delete access. */
    file = CreateFileA(archive_path, GENERIC_READ | GENERIC_WRITE | DELETE,
                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        failure = "The caller lost access to the replacement archive";
        goto cleanup;
    }

cleanup:
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    if (archive != NULL) {
        zip_discard(archive);
    }
    if (original_descriptor != NULL) {
        LocalFree(original_descriptor);
    }
    if (security_descriptor != NULL) {
        LocalFree(security_descriptor);
    }
    if (system_sid != NULL) {
        LocalFree(system_sid);
    }
    if (archive_path[0] != '\0') {
        DeleteFileA(archive_path);
    }

    if (failure != NULL) {
        fail_msg("%s", failure);
    }
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_update_system_owned_archive),
    };

    if (!set_restore_privilege(TRUE)) {
        fprintf(stderr, "Skipping: SeRestorePrivilege is not available\n");
        return 77;
    }

    if (!set_restore_privilege(FALSE)) {
        fprintf(stderr, "Could not disable SeRestorePrivilege\n");
        return 1;
    }
    if (token_owner_is_system()) {
        fprintf(stderr, "Skipping: the process token owner is LocalSystem or could not be determined\n");
        return 77;
    }

    return cmocka_run_group_tests(tests, NULL, NULL);
}
