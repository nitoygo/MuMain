#include "stdafx.h"
#include "PlayerTextureScope.h"

#include "Core/Content/ContentStore.h"
#include "Render/Sprites/GlobalBitmap.h"
#include "Render/Sprites/GpuUploadSkip.h"

PlayerTextureScope::PlayerTextureScope()
{
    Bitmaps.UnloadAllImages();
    Content::SetMounts(Content::DefaultMounts());
    Render::Sprites::SetGpuUploadsSkipped(true);
}

PlayerTextureScope::~PlayerTextureScope()
{
    Bitmaps.UnloadAllImages();
    Content::SetMounts(Content::DefaultMounts());
    Render::Sprites::SetGpuUploadsSkipped(false);
}
