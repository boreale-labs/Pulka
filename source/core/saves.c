// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/saves.h"

#include <stdio.h>
#include <string.h>
#include <switch.h>

#include "bl_trace.h"

#define MOUNT_NAME "pssave"

int core_save_users(CoreSaveUser *out, int max)
{
    const Result ri = accountInitialize(AccountServiceType_Application);
    if (R_FAILED(ri)) {
        BL_TRACE(BL_LOG_WARN, "core", "account service open failed: 0x%08X", (unsigned)ri);
        return -1;
    }
    BL_TRACE(BL_LOG_DEBUG, "core", "account service opened");
    AccountUid uids[ACC_USER_LIST_SIZE];
    s32        total = 0;
    int        n = -1;
    const Result rl = accountListAllUsers(uids, ACC_USER_LIST_SIZE, &total);
    BL_TRACE(BL_LOG_DEBUG, "core", "account list rc=0x%08X total=%d", (unsigned)rl, (int)total);
    if (R_SUCCEEDED(rl)) {
        n = 0;
        for (s32 i = 0; i < total && n < max; i++) {
            if (!accountUidIsValid(&uids[i])) continue;
            CoreSaveUser *u = &out[n++];
            memset(u, 0, sizeof(*u));
            u->uid[0] = uids[i].uid[0];
            u->uid[1] = uids[i].uid[1];
            AccountProfile     profile;
            AccountProfileBase base;
            if (R_SUCCEEDED(accountGetProfile(&profile, uids[i]))) {
                memset(&base, 0, sizeof(base));
                if (R_SUCCEEDED(accountProfileGet(&profile, NULL, &base))) {
                    size_t len = strnlen(base.nickname, sizeof(base.nickname));
                    if (len >= CORE_SAVE_NAME_MAX) len = CORE_SAVE_NAME_MAX - 1;
                    memcpy(u->name, base.nickname, len);
                    u->name[len] = 0;
                }
                accountProfileClose(&profile);
            }
        }
    }
    accountExit();
    BL_TRACE(BL_LOG_DEBUG, "core", "account service closed, %d users", n);
    return n;
}

int core_save_users_all(CoreSaveUser *out, int max)
{
    if (max < 3) return core_save_users(out, max);
    const int n = core_save_users(out, max - 2);
    if (n < 0) return n;
    memset(&out[n], 0, 2 * sizeof(out[0]));
    out[n].uid[1] = CORE_SAVE_DEVICE;
    out[n + 1].uid[1] = CORE_SAVE_BCAT;
    return n + 2;
}

int core_save_titles(const CoreSaveUser *user, u64 *out, int max)
{
    const int           shared = core_save_shared_kind(user);
    const FsSaveDataType want = shared == CORE_SAVE_DEVICE ? FsSaveDataType_Device
                              : shared == CORE_SAVE_BCAT   ? FsSaveDataType_Bcat
                                                           : FsSaveDataType_Account;
    FsSaveDataInfoReader reader;
    const Result ro = fsOpenSaveDataInfoReader(&reader, FsSaveDataSpaceId_User);
    if (R_FAILED(ro)) {
        BL_TRACE(BL_LOG_WARN, "core", "save info reader open failed: 0x%08X", (unsigned)ro);
        return -1;
    }
    BL_TRACE(BL_LOG_DEBUG, "core", "listing saves, kind=%d", shared);
    int  n = 0;
    bool failed = false;
    for (;;) {
        FsSaveDataInfo info[32];
        s64            got = 0;
        const Result rr = fsSaveDataInfoReaderRead(&reader, info, 32, &got);
        if (R_FAILED(rr)) {
            BL_TRACE(BL_LOG_WARN, "core", "save info read failed: 0x%08X", (unsigned)rr);
            failed = true;
            break;
        }
        if (got <= 0) break;
        for (s64 i = 0; i < got && n < max; i++) {
            if (info[i].save_data_type != want || !info[i].application_id) continue;
            if (!shared && (info[i].uid.uid[0] != user->uid[0] || info[i].uid.uid[1] != user->uid[1])) continue;
            bool seen = false;
            for (int k = 0; k < n && !seen; k++) seen = out[k] == info[i].application_id;
            if (!seen) out[n++] = info[i].application_id;
        }
    }
    fsSaveDataInfoReaderClose(&reader);
    BL_TRACE(BL_LOG_DEBUG, "core", "save titles: %d found, failed=%d", n, (int)failed);
    return failed && n == 0 ? -1 : n;
}

// A save with no account behind it (device, BCAT) opened by its attributes and mounted as a device.
static Result mount_shared(int shared, u64 app_id, bool writable, char *root, size_t root_size)
{
    // The system manages the data it downloaded for a game: it is read, never written.
    if (shared == CORE_SAVE_BCAT && writable) {
        BL_TRACE(BL_LOG_WARN, "core", "refusing writable mount of BCAT data for %016llX", (unsigned long long)app_id);
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    }
    FsSaveDataAttribute attr;
    memset(&attr, 0, sizeof(attr));
    attr.application_id = app_id;
    attr.save_data_type = shared == CORE_SAVE_BCAT ? FsSaveDataType_Bcat : FsSaveDataType_Device;
    FsFileSystem fs;
    Result       rc = writable ? fsOpenSaveDataFileSystem(&fs, FsSaveDataSpaceId_User, &attr)
                               : fsOpenReadOnlySaveDataFileSystem(&fs, FsSaveDataSpaceId_User, &attr);
    BL_TRACE(BL_LOG_DEBUG, "core", "open shared save %016llX kind=%d writable=%d rc=0x%08X", (unsigned long long)app_id,
             shared, (int)writable, (unsigned)rc);
    if (R_FAILED(rc)) return rc;
    if (fsdevMountDevice(MOUNT_NAME, fs) < 0) {
        BL_TRACE(BL_LOG_WARN, "core", "mounting shared save %016llX failed", (unsigned long long)app_id);
        fsFsClose(&fs);
        return MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
    }
    snprintf(root, root_size, "%s:/", MOUNT_NAME);
    return 0;
}

Result core_save_mount(const CoreSaveUser *user, u64 app_id, bool writable, char *root, size_t root_size)
{
    if (core_save_shared_kind(user)) return mount_shared(core_save_shared_kind(user), app_id, writable, root, root_size);
    AccountUid uid;
    uid.uid[0] = user->uid[0];
    uid.uid[1] = user->uid[1];
    const Result rc = writable ? fsdevMountSaveData(MOUNT_NAME, app_id, uid)
                               : fsdevMountSaveDataReadOnly(MOUNT_NAME, app_id, uid);
    BL_TRACE(BL_LOG_DEBUG, "core", "mount save %016llX writable=%d rc=0x%08X", (unsigned long long)app_id,
             (int)writable, (unsigned)rc);
    if (R_SUCCEEDED(rc)) snprintf(root, root_size, "%s:/", MOUNT_NAME);
    else BL_TRACE(BL_LOG_WARN, "core", "save %016llX mount failed: 0x%08X", (unsigned long long)app_id, (unsigned)rc);
    return rc;
}

// The id the console knows that save by, 0 when it has none.
static u64 save_id(const CoreSaveUser *user, u64 app_id, Result *rc)
{
    const int            shared = core_save_shared_kind(user);
    const FsSaveDataType want = shared == CORE_SAVE_DEVICE ? FsSaveDataType_Device
                              : shared == CORE_SAVE_BCAT   ? FsSaveDataType_Bcat
                                                           : FsSaveDataType_Account;
    FsSaveDataInfoReader reader;
    *rc = fsOpenSaveDataInfoReader(&reader, FsSaveDataSpaceId_User);
    if (R_FAILED(*rc)) return 0;
    u64 id = 0;
    while (!id) {
        FsSaveDataInfo info[32];
        s64            got = 0;
        *rc = fsSaveDataInfoReaderRead(&reader, info, 32, &got);
        if (R_FAILED(*rc) || got <= 0) break;
        for (s64 i = 0; i < got && !id; i++) {
            if (info[i].save_data_type != want || info[i].application_id != app_id) continue;
            if (!shared && (info[i].uid.uid[0] != user->uid[0] || info[i].uid.uid[1] != user->uid[1])) continue;
            id = info[i].save_data_id;
        }
    }
    fsSaveDataInfoReaderClose(&reader);
    if (!id && R_SUCCEEDED(*rc)) *rc = MAKERESULT(Module_Libnx, LibnxError_NotFound);
    return id;
}

Result core_save_space(const CoreSaveUser *user, u64 app_id, u64 *size, u64 *journal)
{
    Result    rc;
    const u64 id = save_id(user, app_id, &rc);
    if (id) {
        FsSaveDataExtraData extra;
        memset(&extra, 0, sizeof(extra));
        rc = fsReadSaveDataFileSystemExtraDataBySaveDataSpaceId(&extra, sizeof(extra), FsSaveDataSpaceId_User, id);
        if (R_SUCCEEDED(rc)) {
            *size = (u64)extra.data_size;
            *journal = (u64)extra.journal_size;
        }
    }
    BL_TRACE(BL_LOG_DEBUG, "core", "save %016llX space rc=0x%08X", (unsigned long long)app_id, (unsigned)rc);
    return rc;
}

Result core_save_extend(const CoreSaveUser *user, u64 app_id, u64 size)
{
    u64    now = 0, journal = 0;
    Result rc = core_save_space(user, app_id, &now, &journal);
    if (R_FAILED(rc) || size <= now) return rc;
    const u64 id = save_id(user, app_id, &rc);
    if (id) rc = fsExtendSaveDataFileSystem(FsSaveDataSpaceId_User, id, (s64)size, (s64)journal);
    BL_TRACE(BL_LOG_INFO, "core", "save %016llX extended from %llu to %llu rc=0x%08X", (unsigned long long)app_id,
             (unsigned long long)now, (unsigned long long)size, (unsigned)rc);
    return rc;
}

Result core_save_commit(void)
{
    const Result rc = fsdevCommitDevice(MOUNT_NAME);
    BL_TRACE(BL_LOG_DEBUG, "core", "save commit rc=0x%08X", (unsigned)rc);
    if (R_FAILED(rc)) BL_TRACE(BL_LOG_WARN, "core", "save commit failed: 0x%08X", (unsigned)rc);
    return rc;
}

void core_save_unmount(void)
{
    fsdevUnmountDevice(MOUNT_NAME);
    BL_TRACE(BL_LOG_DEBUG, "core", "save unmounted");
}
