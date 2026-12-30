#!/usr/bin/env python3
"""effect_ledger.py against throwaway source trees."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[3] / "tools" / "effects" / "effect_ledger.py"

EFFECT_SWITCHES = """
void CreateEffect(int Type)
{
    switch (Type)
    {
    case MODEL_SPEAR:
    case MODEL_SPEAR + 1:
        CreateParticle(BITMAP_SPARK, p, a, l); // a child: spawned by a type's own code
        break;
    }
}
"""

ATTACK = """
#include "x.h"
const int kBig = 1'000'000;
/* CreateEffect(MODEL_COMMENTED) never runs */
void AttackStage(Character* c)
{
    switch (c->Skill)
    {
    case AT_SKILL_DEATHSTAB:
        PlayBuffer(SOUND_SKILL_SWORD2);
        CreateEffect(MODEL_SPEAR, p, a, l, 1, o);
        CreateEffect(MODEL_SPEAR, p, a, l, 1, o);
        break;
    }
    const char* text = "CreateJoint(MODEL_IN_A_STRING)";
}
void Footsteps()
{
    PlayBuffer(SOUND_WALK); // no spawn in this function: not a cue's sound
}
"""


class EffectLedgerTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        self.write("Render/Effects/ZzzEffect.cpp", EFFECT_SWITCHES)
        self.write("Engine/Object/ZzzCharacter.cpp", ATTACK)

    def write(self, name, text):
        path = self.root / "src" / "source" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def run_tool(self, command):
        return subprocess.run([sys.executable, "-I", str(SCRIPT), command, "--root", str(self.root)],
                              capture_output=True, text=True)

    def ledger(self):
        return (self.root / "tests" / "effects" / "ledger" / "EffectLedger.tsv").read_text(encoding="utf-8")

    def set_status(self, needle, status):
        path = self.root / "tests" / "effects" / "ledger" / "EffectLedger.tsv"
        lines = path.read_text(encoding="utf-8").splitlines()
        lines = [line.rsplit("\t", 1)[0] + "\t" + status if needle in line else line for line in lines]
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    def test_the_systems_runtime_is_not_scanned(self):
        # What the runtime creates, a system file decides (spawnType): its calls are not places of their own.
        self.write("Render/Effects/Systems/GameSystems.cpp",
                   "void CreateType(int type)\n{\n    CreateParticle(type, p, a, l);\n}\n")
        self.assertEqual(self.run_tool("update").returncode, 0)
        self.assertNotIn("Render/Effects/Systems/", self.ledger())

    def test_update_lists_type_cases_spawns_and_the_sounds_beside_them(self):
        self.assertEqual(self.run_tool("update").returncode, 0)
        rows = self.ledger().splitlines()[1:]
        self.assertEqual(rows, [
            "child\tRender/Effects/ZzzEffect.cpp\tCreateEffect\tMODEL_SPEAR|MODEL_SPEAR+1\tCreateParticle(BITMAP_SPARK)\t1\tnative",
            "sound\tEngine/Object/ZzzCharacter.cpp\tAttackStage\tAT_SKILL_DEATHSTAB\tPlayBuffer(SOUND_SKILL_SWORD2)\t1\tnative",
            "spawn\tEngine/Object/ZzzCharacter.cpp\tAttackStage\tAT_SKILL_DEATHSTAB\tCreateEffect(MODEL_SPEAR)\t1\tnative",
            "spawn\tEngine/Object/ZzzCharacter.cpp\tAttackStage\tAT_SKILL_DEATHSTAB\tCreateEffect(MODEL_SPEAR)\t2\tnative",
            "type\tRender/Effects/ZzzEffect.cpp\tCreateEffect\teffect.create\tMODEL_SPEAR\t1\tnative",
            "type\tRender/Effects/ZzzEffect.cpp\tCreateEffect\teffect.create\tMODEL_SPEAR+1\t1\tnative",
        ])
        self.assertEqual(self.run_tool("check").returncode, 0)

    def test_a_new_spawn_fails_the_check_until_the_ledger_is_updated(self):
        self.run_tool("update")
        self.write("Engine/Object/ZzzCharacter.cpp", ATTACK.replace("break;", "CreateJoint(MODEL_NEW, p);\n        break;"))
        result = self.run_tool("check")
        self.assertEqual(result.returncode, 1)
        self.assertIn("absent -> native", result.stdout)
        self.run_tool("update")
        self.assertEqual(self.run_tool("check").returncode, 0)

    def test_a_spawn_gone_without_a_replacement_stays_in_the_ledger_as_missing(self):
        self.run_tool("update")
        self.write("Engine/Object/ZzzCharacter.cpp", ATTACK.replace("        CreateEffect(MODEL_SPEAR, p, a, l, 1, o);\n", "", 1))
        self.run_tool("update")
        self.assertIn("CreateEffect(MODEL_SPEAR)\t2\tmissing", self.ledger())
        result = self.run_tool("check")
        self.assertEqual(result.returncode, 1)
        self.assertIn("gone from the code with no replacement", result.stdout)

        self.set_status("CreateEffect(MODEL_SPEAR)\t2", "removed:drawn by the other spear")
        self.assertEqual(self.run_tool("check").returncode, 0)

    def test_a_replacement_must_exist(self):
        self.run_tool("update")
        self.write("Engine/Object/ZzzCharacter.cpp", ATTACK.replace("CreateEffect(MODEL_SPEAR, p, a, l, 1, o);", ""))
        self.run_tool("update")
        self.set_status("CreateEffect(MODEL_SPEAR)", "system:skill.deathStab.cast")
        result = self.run_tool("check")
        self.assertEqual(result.returncode, 1)
        self.assertIn("no effect system named 'skill.deathStab.cast'", result.stdout)

        system = self.root / "src" / "bin" / "Data" / "Effects" / "Systems" / "skills" / "skill.deathStab.cast.json"
        system.parent.mkdir(parents=True)
        system.write_text(json.dumps({"formatVersion": 1}), encoding="utf-8")
        self.assertEqual(self.run_tool("check").returncode, 0)

    def test_update_keeps_every_status_it_did_not_have_to_change(self):
        self.run_tool("update")
        self.write("Engine/Object/ZzzCharacter.cpp", ATTACK.replace("PlayBuffer(SOUND_SKILL_SWORD2);", ""))
        self.run_tool("update")
        self.set_status("PlayBuffer(SOUND_SKILL_SWORD2)", "hook:PlayDeathStabSound")
        self.run_tool("update")
        self.assertIn("PlayBuffer(SOUND_SKILL_SWORD2)\t1\thook:PlayDeathStabSound", self.ledger())

    def test_a_catalogue_the_ledger_lists_must_be_there(self):
        catalogue = self.root / "src" / "bin" / "Data" / "Effects" / "EffectTypes.json"
        catalogue.parent.mkdir(parents=True)
        catalogue.write_text(json.dumps({"formatVersion": 1, "kind": "effect", "types": [
            {"name": "spear", "code": "MODEL_SPEAR", "create": {}},
        ]}), encoding="utf-8")
        self.run_tool("update")
        self.assertEqual(self.run_tool("check").returncode, 0)
        catalogue.unlink()
        result = self.run_tool("check")
        self.assertEqual(result.returncode, 1)
        self.assertIn("Data/Effects/EffectTypes.json: the ledger lists its rows", result.stdout)

    def test_a_type_whose_catalogue_entry_names_a_system_accounts_for_its_cases(self):
        self.run_tool("update")
        catalogue = self.root / "src" / "bin" / "Data" / "Effects" / "EffectTypes.json"
        catalogue.parent.mkdir(parents=True)
        catalogue.write_text(json.dumps({"formatVersion": 1, "kind": "effect", "types": [
            {"name": "spear", "code": "MODEL_SPEAR", "system": "skill.spear"},
            {"name": "spear2", "code": "MODEL_SPEAR+1", "systemVariants": [{"subTypes": [1], "system": "skill.spear"}]},
        ]}), encoding="utf-8")
        self.write("Render/Effects/ZzzEffect.cpp", EFFECT_SWITCHES.replace("    case MODEL_SPEAR:\n", ""))
        self.run_tool("update")
        ledger = self.ledger()
        self.assertIn("type\tRender/Effects/ZzzEffect.cpp\tCreateEffect\teffect.create\tMODEL_SPEAR\t1\tsystem:skill.spear",
                      ledger)
        self.assertIn("type\tData/Effects/EffectTypes.json\tspear\teffect.system\tMODEL_SPEAR\t1\tsystem:skill.spear", ledger)
        self.assertIn("effect.system.subTypes 1\tMODEL_SPEAR+1\t1\tsystem:skill.spear", ledger)
        # Its case's own child moved with it: that is the system's to account for.
        result = self.run_tool("check")
        self.assertIn("no effect system named 'skill.spear'", result.stdout)


if __name__ == "__main__":
    unittest.main()
