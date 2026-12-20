#pragma once

#include "Render/Models/Gltf/GlbLoader.h"
#include "Render/Models/ZzzBMD.h"

#include <filesystem>
#include <string>

// Opens a model as CLoadData::AccessModel does: `<folder><stem>.glb` when it is there, else `<folder><stem>.bmd`.
// `folder` ends with a separator, as BMD::Open2 takes it.
inline bool OpenGameModelFile(BMD& model, const std::wstring& folder, const std::wstring& stem)
{
    const std::filesystem::path glb = folder + stem + L".glb";
    if (std::filesystem::exists(glb))
    {
        std::string reason;
        return Render::Models::Gltf::LoadGlbAsModel(model, glb, reason);
    }
    return model.Open2(folder.c_str(), (stem + L".bmd").c_str());
}
