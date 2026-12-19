// CameraUtility.cpp - Camera movement and positioning utilities
// Extracted from ZzzScene.cpp as part of scene refactoring

#include "stdafx.h"
#include "Core/Input/KeyBindings.h"
#include "CameraUtility.h"
#include "CameraManager.h"
#include "Camera/CameraMove.h"
#include "Render/Terrain/ZzzLodTerrain.h"

// External variable declarations
extern short g_shCameraLevel;
extern float g_fSpecialHeight;

/**
 * @brief Handles the camera keys (next camera mode, reset view, zoom lock; F9, F11 and F10 by default).
 *
 * Lives at this layer so the keys work the same regardless of which camera is active.
 */
static void HandleCameraHotkeys()
{
    if (Core::Input::IsActionPressed(Core::Input::KeyAction::CameraNextMode))
        CameraManager::Instance().CycleToNextMode();
    if (Core::Input::IsActionPressed(Core::Input::KeyAction::CameraResetView))
        CameraManager::Instance().ResetActiveView();
    if (Core::Input::IsActionPressed(Core::Input::KeyAction::CameraZoomLock))
        CameraManager::Instance().ToggleZoomLock();
}

/**
 * @brief Main camera controller - delegates to CameraManager
 * @return True if camera is locked
 */
bool MoveMainCamera()
{
    HandleCameraHotkeys();

    // Update active camera through manager
    bool result = CameraManager::Instance().Update();

    // Cache active camera pointer for TestFrustrum shim
    CacheActiveFrustum();

    return result;
}
