#include "data/motion_library.h"

#include <stdexcept>

#include "core/file_reader.h"
#include "core/text.h"
#include "data/people.h"

namespace fl {

MotionSet MotionLibrary::load(const Install& install, const std::set<std::string>& wanted) {
    if (wanted.empty()) return {};
    const std::lock_guard<std::mutex> guard(lock_);
    if (!indexed_) {
        std::vector<Archive> files;
        std::map<std::string, Entry> index;
        for (const std::string& path : motion_files(install)) {
            try {
                const FileReader file(path);
                ++files_opened_;
                UtfIndex directory = index_utf(file, {"Animation", "Script"});
                bytes_read_ += file.bytes_read();
                for (const auto& script : directory.entries)
                    index.try_emplace(lower(script.name), Entry{files.size(), script.offset});
                directory.entries.clear();
                files.push_back({path, std::move(directory)});
            } catch (const std::exception& error) {
                throw std::runtime_error(path + ": " + error.what());
            }
        }
        files_ = std::move(files);
        index_ = std::move(index);
        indexed_ = true;
    }

    MotionSet motions;
    std::map<size_t, std::vector<decltype(index_)::const_iterator>> missing;
    for (const std::string& name : wanted) {
        const auto cached = decoded_.find(name);
        if (cached != decoded_.end()) {
            motions.insert(*cached);
            continue;
        }
        const auto entry = index_.find(name);
        if (entry != index_.end()) missing[entry->second.file].push_back(entry);
    }
    for (const auto& group : missing) {
        const Archive& archive = files_[group.first];
        try {
            const FileReader file(archive.path);
            ++files_opened_;
            for (const auto& entry : group.second) {
                const UtfBranch branch = read_utf_branch(file, archive.index, entry->second.offset);
                auto motion = std::make_shared<const Motion>(read_motion(branch.root));
                decoded_.emplace(entry->first, motion);
                motions.emplace(entry->first, std::move(motion));
            }
            bytes_read_ += file.bytes_read();
        } catch (const std::exception& error) {
            throw std::runtime_error(archive.path + ": " + error.what());
        }
    }
    return motions;
}

size_t MotionLibrary::files_opened() const {
    const std::lock_guard<std::mutex> guard(lock_);
    return files_opened_;
}

size_t MotionLibrary::bytes_read() const {
    const std::lock_guard<std::mutex> guard(lock_);
    return bytes_read_;
}

MotionSet load_character_motions(const Install& install, const std::set<std::string>& wanted) {
    if (install.motions) return install.motions->load(install, wanted);
    return MotionLibrary().load(install, wanted);
}

}  // namespace fl
