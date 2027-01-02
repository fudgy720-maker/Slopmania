#include "MapInstaller.hpp"
#include "miniz.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <set>
#include <string>
#include <strings.h>
#include <vector>

namespace {
const char* SONGS_DIR = "/data/osumania/Songs";

bool isDirectory(const std::string& path) {
    struct stat st {};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool ensureDirectory(const std::string& path) {
    if (mkdir(path.c_str(), 0777) == 0 || errno == EEXIST)
        return isDirectory(path);
    return false;
}

bool ensureParents(const std::string& path) {
    size_t slash = path.find('/', 1);
    while (slash != std::string::npos) {
        if (!ensureDirectory(path.substr(0, slash)))
            return false;
        slash = path.find('/', slash + 1);
    }
    return true;
}

bool copyTree(const std::string& source, const std::string& target) {
    struct stat st {};
    if (lstat(source.c_str(), &st) != 0)
        return false;
    if (S_ISDIR(st.st_mode)) {
        if (!ensureDirectory(target))
            return false;
        DIR* dir = opendir(source.c_str());
        if (!dir)
            return false;
        bool ok = true;
        dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
                continue;
            if (!copyTree(source + "/" + entry->d_name,
                          target + "/" + entry->d_name))
                ok = false;
        }
        closedir(dir);
        return ok;
    }
    if (!S_ISREG(st.st_mode) || !ensureParents(target))
        return false;
    FILE* in = fopen(source.c_str(), "rb");
    FILE* out = fopen(target.c_str(), "wb");
    if (!in || !out) {
        if (in) fclose(in);
        if (out) fclose(out);
        return false;
    }
    char buffer[16384];
    bool ok = true;
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), in)) != 0) {
        if (fwrite(buffer, 1, n, out) != n) {
            ok = false;
            break;
        }
    }
    if (ferror(in)) ok = false;
    if (fclose(in) != 0) ok = false;
    if (fclose(out) != 0) ok = false;
    return ok;
}

void findArchives(const std::string& root, unsigned depth,
                  std::set<std::string>& seen, std::vector<std::string>& out) {
    if (depth > 10 || !isDirectory(root))
        return;
    DIR* dir = opendir(root.c_str());
    if (!dir)
        return;
    dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        std::string path = root + "/" + entry->d_name;
        struct stat st {};
        if (lstat(path.c_str(), &st) != 0 || S_ISLNK(st.st_mode))
            continue;
        if (S_ISDIR(st.st_mode)) {
            findArchives(path, depth + 1, seen, out);
        } else if (S_ISREG(st.st_mode)) {
            size_t n = strlen(entry->d_name);
            if (n >= 4 && !strcasecmp(entry->d_name + n - 4, ".osz") &&
                seen.insert(path).second)
                out.push_back(path);
        }
    }
    closedir(dir);
}

std::string safeName(const std::string& filename) {
    size_t slash = filename.find_last_of('/');
    std::string name = filename.substr(slash == std::string::npos ? 0 : slash + 1);
    size_t dot = name.find_last_of('.');
    if (dot != std::string::npos)
        name.resize(dot);
    std::string out;
    for (unsigned char ch : name) {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')
            out.push_back(ch);
        else if (ch == ' ' || ch == '.')
            out.push_back('_');
    }
    return out.empty() ? "beatmap" : out;
}

bool safeArchivePath(const std::string& name) {
    if (name.empty() || name[0] == '/' || name.find('\\') != std::string::npos)
        return false;
    size_t start = 0;
    while (start < name.size()) {
        size_t end = name.find('/', start);
        std::string part = name.substr(start, end == std::string::npos
                                                  ? std::string::npos
                                                  : end - start);
        if (part.empty() || part == "." || part == "..")
            return false;
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return true;
}

bool extractArchive(const std::string& archive, const std::string& target,
                    const MapInstaller::StatusCallback& status, unsigned mapIndex,
                    unsigned mapCount) {
    mz_zip_archive zip {};
    if (!mz_zip_reader_init_file(&zip, archive.c_str(), 0))
        return false;
    bool ok = ensureDirectory(target);
    mz_uint count = mz_zip_reader_get_num_files(&zip);
    for (mz_uint i = 0; ok && i < count; ++i) {
        mz_zip_archive_file_stat file {};
        if (!mz_zip_reader_file_stat(&zip, i, &file)) {
            ok = false;
            break;
        }
        std::string relative = file.m_filename;
        while (!relative.empty() && relative.back() == '/')
            relative.pop_back();
        if (relative.empty() || !safeArchivePath(relative))
            continue;
        const std::string output = target + "/" + relative;
        if (status) {
            status("Installing map " + std::to_string(mapIndex) + "/" +
                   std::to_string(mapCount) + " (" + std::to_string(i + 1) +
                   "/" + std::to_string(count) + ")");
        }
        if (file.m_is_directory) {
            ok = ensureParents(output + "/_") && ensureDirectory(output);
        } else {
            ok = ensureParents(output) &&
                 mz_zip_reader_extract_to_file(&zip, i, output.c_str(), 0);
        }
    }
    mz_zip_reader_end(&zip);
    return ok;
}
}

bool MapInstaller::prepareLibrary() {
    if (!ensureDirectory("/data") || !ensureDirectory("/data/osumania") ||
        !ensureDirectory(SONGS_DIR))
        return false;
    DIR* songs = opendir(SONGS_DIR);
    if (!songs)
        return false;
    bool empty = true;
    dirent* entry;
    while ((entry = readdir(songs)) != nullptr) {
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) {
            empty = false;
            break;
        }
    }
    closedir(songs);
    if (!empty || !isDirectory("/app0/assets/default_songs"))
        return true;

    DIR* defaults = opendir("/app0/assets/default_songs");
    if (!defaults)
        return false;
    bool ok = true;
    while ((entry = readdir(defaults)) != nullptr) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        if (!copyTree(std::string("/app0/assets/default_songs/") + entry->d_name,
                      std::string(SONGS_DIR) + "/" + entry->d_name))
            ok = false;
    }
    closedir(defaults);
    return ok;
}

int MapInstaller::installFromUsb(const StatusCallback& status) {
    std::set<std::string> seen;
    std::vector<std::string> archives;
    for (int i = 0; i < 8; ++i) {
        const std::string root = "/mnt/usb" + std::to_string(i);
        findArchives(root, 0, seen, archives);
        findArchives(root + "/Songs", 0, seen, archives);
        findArchives(root + "/osumania", 0, seen, archives);
    }

    int installed = 0;
    for (size_t i = 0; i < archives.size(); ++i) {
        const std::string base = safeName(archives[i]);
        std::string target = std::string(SONGS_DIR) + "/" + base;
        struct stat st {};
        unsigned suffix = 2;
        while (lstat(target.c_str(), &st) == 0) {
            target = std::string(SONGS_DIR) + "/" + base + "_" +
                     std::to_string(suffix);
            ++suffix;
        }
        if (extractArchive(archives[i], target, status,
                           static_cast<unsigned>(i + 1),
                           static_cast<unsigned>(archives.size())))
            ++installed;
        else
            rmdir(target.c_str());
    }
    if (status)
        status("Installed " + std::to_string(installed) + " maps!");
    return installed;
}
