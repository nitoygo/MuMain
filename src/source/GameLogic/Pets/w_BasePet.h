#pragma once

// Relative path lets standalone cppcheck resolve the pointer macros without global header analysis.
#include "../../Core/Globals/_define.h"
#include "w_PetAction.h"
#include "Render/Models/ZzzBMD.h"

SmartPointer(PetObject);
class PetObject
{
public:
    enum ActionType {
        eAction_Stand = 0,
        eAction_Move,
        eAction_Attack,
        eAction_Skill,
        eAction_Birth,
        eAction_Dead,
        eAction_End
    };

public:
    static PetObjectPtr Make();
    virtual ~PetObject();

public:
    OBJECT* GetObject() { return m_obj; }
    bool IsSameOwner(OBJECT* Owner);
    bool IsSameObject(OBJECT* Owner, int itemType);
    void SetActions(ActionType type, PetActionPtr action, float speed);
    void SetCommand(int targetKey, ActionType cmdType);

    void SetScale(float scale = 0.0f);
    void SetBlendMesh(int blendMesh = -1);

public:
    bool Create(int itemType, int modelType, vec3_t Position, CHARACTER* Owner, int SubType, int LinkBone);
    void Release();
    void Update(bool bForceRender = false);
    // Whether the frame's view shows it; part of CullWorld.
    void Cull();
    void Render(bool bForceRender = false) const;

private:
    bool UpdateMove(double tick, bool bForceRender = false);
    bool UpdateModel(double tick, bool bForceRender = false);
    bool UpdateSound(double tick, bool bForceRender = false);

    bool CreateEffect(double tick, bool bForceRender = false);

private:
    void Init();
    PetObject();

public:
    typedef std::map<ActionType, PetActionPtr> ActionMap;
    typedef std::map< ActionType, float > SpeedMap;

private:
    ActionMap m_actionMap;
    SpeedMap m_speedMap;

    CHARACTER* m_pOwner;
    OBJECT* m_obj;
    int m_targetKey;
    int m_itemType;

    // The frame clock (WorldTime) when it was made; its actions pulse by the time since, in milliseconds.
    double m_createdAt = 0.0;

    ActionType m_moveType;
    ActionType m_oldMoveType;
};
