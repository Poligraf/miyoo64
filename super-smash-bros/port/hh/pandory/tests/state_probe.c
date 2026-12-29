/* state_probe.c: test builds only (make PLAT=pandory PROBE=1): each change of the scene and of the two players' fighters on
 * stderr, for tests/fight_test.py. "STATE <tick> scene <n>", "STATE <tick> P<n> <what it does> x <x> y <y> dmg <percent>". */
#include <stdio.h>
#include <ssb_types.h>
#include <sc/scene.h>
#include <sc/scmanager.h>
#include <ft/fighter.h>

static const char *name(s32 s)
{
    if (s >= nFTCommonStatusSpecialStart) return "special";
    if (s >= nFTCommonStatusAttack11 && s <= nFTCommonStatusAttackAirEnd) return "attack";
    if (s >= nFTCommonStatusWalkSlow && s <= nFTCommonStatusWalkFast) return "walk";
    if (s == nFTCommonStatusDash || s == nFTCommonStatusRun) return "run";
    if (s >= nFTCommonStatusKneeBend && s <= nFTCommonStatusJumpAerialB) return "jump";
    if (s >= nFTCommonStatusGuardStart && s <= nFTCommonStatusGuardEnd) return "shield";
    if (s >= nFTCommonStatusCatch && s <= nFTCommonStatusCatchWait) return "grab";
    if (s == nFTCommonStatusAppeal) return "taunt";
    if (s == nFTCommonStatusWait) return "stand";
    return "other";
}

void pandory_state_probe(int tick)
{
    static int scene = -1, was[2] = { -1, -1 }, pause = -1;
    int i;
    if (scene != gSCManagerSceneData.scene_curr)
    {
        scene = gSCManagerSceneData.scene_curr;
        was[0] = was[1] = -1;
        fprintf(stderr, "STATE %d scene %d\n", tick, scene);
    }
    if (scene != nSCKindVSBattle || gSCManagerBattleState == NULL) return;
    if (pause != gSCManagerBattleState->game_status)
    {
        pause = gSCManagerBattleState->game_status;
        fprintf(stderr, "STATE %d game %s\n", tick, pause == nSCBattleGameStatusGo ? "runs" : pause == nSCBattleGameStatusPause ? "paused" : "waits");
    }
    for (i = 0; i < 2; i++)
    {
        GObj *g = gSCManagerBattleState->players[i].fighter_gobj;
        FTStruct *fp;
        if (g == NULL || (fp = ftGetStruct(g)) == NULL) continue;
        if (fp->status_id == was[i] && tick % 10 != 0) continue;
        was[i] = fp->status_id;
        fprintf(stderr, "STATE %d P%d %s x %d y %d dmg %d pk %d\n", tick, i + 1, name(fp->status_id), (int)DObjGetStruct(g)->translate.vec.f.x,
                (int)DObjGetStruct(g)->translate.vec.f.y, (int)fp->percent_damage, (int)fp->pkind);
    }
}
