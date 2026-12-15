#pragma once
namespace recovery {
constexpr UINT timer = 736;
constexpr unsigned interval = 60000;
constexpr uint64_t budget = 2ull * 1024 * 1024 * 1024;
Str rootOverride;
Str directory() {
    if (!rootOverride.empty())
        return rootOverride;
    wchar_t base[32768];
    auto n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, DWORD(size(base)));
    return n && n < size(base) ? Str(base) + L"\\Rx-PS-Recovery" : Str();
}
Str makePath(const Str& source) {
    auto dir = directory();
    check(!dir.empty(), L"找不到本机恢复目录。");
    CreateDirectoryW(dir.c_str(), nullptr);
    auto attr = GetFileAttributesW(dir.c_str());
    check(attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) &&
              !(attr & FILE_ATTRIBUTE_REPARSE_POINT), L"无法使用本机恢复目录。");
    auto name = stem(source).substr(0, 48);
    if (name.empty())
        name = L"未命名";
    for (auto& ch : name)
        if (ch < 32 || wcschr(L"<>:\"/\\|?*", ch))
            ch = L'_';
    return dir + L"\\" + name + L" " + uniqueSuffix() + L".rxp";
}
bool snapshotName(const wchar_t* name) {
    const size_t length = wcslen(name);
    if (length < 44 || length > 91 || wcscmp(name + length - 4, L".rxp") != 0)
        return false;
    const auto suffix = name + length - 43;
    if (suffix[0] != L' ' || suffix[1] != L'{' || suffix[38] != L'}')
        return false;
    for (int i = 2; i < 38; ++i) {
        wchar_t ch = suffix[i];
        bool separator = i == 10 || i == 15 || i == 20 || i == 25;
        bool hex = (ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'F') || (ch >= L'a' && ch <= L'f');
        if (separator ? ch != L'-' : !hex)
            return false;
    }
    return true;
}
struct Snapshot {
    Str path;
    HANDLE lock = INVALID_HANDLE_VALUE;
    uint64_t version = 0;
    FileRevision revision;
    Snapshot() = default;
    Snapshot(Snapshot&& other) noexcept { swap(other); }
    Snapshot& operator=(Snapshot&& other) noexcept {
        swap(other);
        return *this;
    }
    ~Snapshot() { release(); }
    void swap(Snapshot& other) noexcept {
        path.swap(other.path);
        std::swap(lock, other.lock);
        std::swap(version, other.version);
        std::swap(revision, other.revision);
    }
    void release() noexcept {
        if (lock != INVALID_HANDLE_VALUE)
            CloseHandle(lock);
        lock = INVALID_HANDLE_VALUE;
        path.clear();
        version = 0;
        revision = {};
    }
    void clearOwned() {
        if (lock != INVALID_HANDLE_VALUE && revision.state == FileRevision::Present) {
            HANDLE handle = CreateFileW(path.c_str(), DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ, nullptr,
                                        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (handle != INVALID_HANDLE_VALUE) {
                FILE_DISPOSITION_INFO deletion{TRUE};
                if (sameRevision(revision, fileRevision(handle)))
                    SetFileInformationByHandle(handle, FileDispositionInfo, &deletion, sizeof(deletion));
                CloseHandle(handle);
            }
        }
        release();
    }
};
Snapshot active;
struct Entry {
    Str path;
    FILETIME modified;
    uint64_t bytes;
};
vector<Entry> entries() {
    vector<Entry> files;
    auto dir = directory();
    if (dir.empty())
        return files;
    auto attr = GetFileAttributesW(dir.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY) ||
        (attr & FILE_ATTRIBUTE_REPARSE_POINT))
        return files;
    WIN32_FIND_DATAW f;
    auto handle = FindFirstFileW((dir + L"\\*.rxp").c_str(), &f);
    if (handle == INVALID_HANDLE_VALUE)
        return files;
    try {
        do {
            if (snapshotName(f.cFileName) &&
                !(f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
                files.push_back({dir + L"\\" + f.cFileName, f.ftLastWriteTime,
                                 (uint64_t(f.nFileSizeHigh) << 32) | f.nFileSizeLow});
        } while (FindNextFileW(handle, &f));
    } catch (...) {
        FindClose(handle);
        throw;
    }
    FindClose(handle);
    sort(files.begin(), files.end(), [](const Entry& a, const Entry& b) {
        return CompareFileTime(&a.modified, &b.modified) > 0;
    });
    return files;
}
HANDLE hold(const Str& path) {
    return CreateFileW((path + L".lock").c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, nullptr,
                       OPEN_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
}
bool available(const Str& path) {
    auto lock = hold(path);
    if (lock == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(lock);
    return true;
}
bool write(Snapshot& snapshot, const Doc& data, const Str& source) {
    if (snapshot.version == data.id)
        return false;
    if (!snapshot.path.empty() && !sameRevision(snapshot.revision, fileRevision(snapshot.path)))
        snapshot.release();
    uint64_t used = 0;
    for (const auto& file : entries())
        if (file.path != snapshot.path)
            used += min(file.bytes, budget);
    check(used < budget, L"本机恢复空间已满，请手动保存，或整理恢复目录。");
    if (snapshot.path.empty()) {
        auto path = makePath(source);
        auto lock = hold(path);
        check(lock != INVALID_HANDLE_VALUE, L"无法锁定本机恢复文件。");
        snapshot.path.swap(path);
        snapshot.lock = lock;
        snapshot.revision.state = FileRevision::Missing;
    }
    safeReplace(snapshot.path, [&](const Str& tmp) {
        studio::writeProject(tmp, data);
        WIN32_FILE_ATTRIBUTE_DATA info;
        check(GetFileAttributesExW(tmp.c_str(), GetFileExInfoStandard, &info) &&
                  ((uint64_t(info.nFileSizeHigh) << 32) | info.nFileSizeLow) <= budget - used,
              L"本机恢复空间不足，请手动保存，或整理恢复目录。");
    }, false, &snapshot.revision, &snapshot.revision);
    snapshot.version = data.id;
    return true;
}
} // namespace recovery
