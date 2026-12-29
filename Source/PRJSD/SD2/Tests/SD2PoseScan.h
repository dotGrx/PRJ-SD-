// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/** Every look of the roster (each wrestler's costumes, the referee's shirt): all meshes are there, reference bone scales 1, and
 *  the body part shapes and the full mesh are bound to the skeleton like the body they are put on */
void SD2TestLooks(TFunctionRef<void(bool, const FString&)> Check, TFunctionRef<void(const FString&)> Info);

/**
 *  Pose scan (SD2CombatTest): plays every skeleton track of both motion banks (sel 0..9: the match packs incl. the
 *  victory poses, the entrance packs) on every different body of the roster (skeleton, bind, size: many wrestlers share
 *  one), unmirrored and mirrored (moveset id bit 15), and checks every frame for anything that would squish or turn the mesh:
 *  - the decoded joint matrices (4.12) stay rotations (unit, orthogonal columns, det +1)
 *  - the skeleton as the mesh shows it (FSD2BonePose + the wrestler's world-space hips placement, ASD2Wrestler::HipsWorldOf /
 *    HipsLocalOf, the leader mesh's reference bones, the component's body scale) matches the game's own skeleton
 *    (FSD2MotionPose::WorldBones): joint positions, bone axes, uniform scale = body scale, no reflection
 *  - a mirrored track (FUN_800206F4, RE/mirror_motion_findings.md) is the left-right reflection of the plain one
 */
void SD2TestPoseScan(TFunctionRef<void(bool, const FString&)> Check, TFunctionRef<void(const FString&)> Info);
