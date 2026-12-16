// The numbering is known from Librelancer (MIT, Data/InfocardManager.cs).
#include "data/texts.h"

#include "assets/dll.h"
#include "core/files.h"

namespace fl {

std::string Texts::name(std::uint32_t id) const {
    const auto found = names.find(id);
    return found == names.end() ? std::string() : found->second;
}

Texts load_texts(const Install& install) {
    std::vector<std::string> files{"resources.dll"};
    files.insert(files.end(), install.resource_dlls.begin(), install.resource_dlls.end());
    Texts texts;
    for (size_t i = 0; i < files.size(); ++i) {
        const std::string path = resolve(install.root, "EXE/" + files[i]);
        if (path.empty()) continue;
        const Bytes bytes = read_file(path);
        const ResourceTexts dll = parse_resource_dll({bytes.data(), bytes.size()});
        const auto base = static_cast<std::uint32_t>(i) << 16;
        for (const auto& name : dll.names) texts.names.emplace(base + name.first, name.second);
        for (const auto& card : dll.infocards) texts.infocards.emplace(base + card.first, card.second);
    }
    return texts;
}

}  // namespace fl
