#include "bundle_index.hpp"

namespace dst768513::early {
Directories::~Directories(){for(auto* h:items)if(h)dst_zip_close(h);}
void Directories::build(const std::filesystem::path& scriptFile) noexcept {
    // Exactly one writer, outside Slot::mu. Missing indexes stay null.
    try {
        const auto root=scriptFile.parent_path();
        for(size_t i=0;i<std::size(bundles);++i)
            items[i]=dst_zip_open((root/bundles[i]).c_str(),0);
    }catch(...){}
    ready.store(true,std::memory_order_release);
}
}
