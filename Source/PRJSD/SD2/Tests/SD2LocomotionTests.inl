// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Walking and running steps recorded in the real game (part of SD2CombatTestCommandlet.cpp's tests)

	void TestLocomotion()
	{
		FMatch M;
		if (!M.Setup(-2099, 0))
		{
			Check(false, TEXT("locomotion: wrestlers"));
			return;
		}
		FSD2Fighter& A = M.A;
		auto Begin = [&](int32 X, int32 Z)
		{
			M.Setup(0, 0);
			Stage(M.B, 0, -6000, 0);
			Stage(A, X, Z, 0);
		};

		// Matt Hardy walking in the ring: +78 a frame along an axis, 56 / 56 diagonally. The frame that starts or changes the walk does not
		// move him (FUN_8003BB74 puts the anchor back under the last pelvis)
		struct FWay { uint16 Pad; int32 X, Z; const TCHAR* Name; };
		for (const FWay& W : { FWay{ SD2Pad::Right, 78, 0, TEXT("right") }, FWay{ SD2Pad::Up, 0, 78, TEXT("up") },
			FWay{ SD2Pad::Up | SD2Pad::Right, 56, 56, TEXT("up right") }, FWay{ SD2Pad::Down | SD2Pad::Left, -56, -56, TEXT("down left") } })
		{
			Begin(-300, 378);
			M.Step(W.Pad, W.Pad);
			const int32 Id = A.Runner.Id, X0 = A.Loco.X, Z0 = A.Loco.Z;
			M.Step(W.Pad);
			Check((uint32)(Id - 0x46) < 4 && FMath::Abs(X0 + 300) < 60 && A.Loco.X - X0 == W.X && A.Loco.Z - Z0 == W.Z,
				FString::Printf(TEXT("locomotion: walking %s: motion %x, step (%d, %d), recorded (%d, %d)"), W.Name, Id, A.Loco.X - X0, A.Loco.Z - Z0, W.X, W.Z));
		}
		M.Step();
		Check(A.IsStandingForTest() && A.Runner.Frame == 2, FString::Printf(TEXT("locomotion: stick let go -> %x frame %d (the idle from frame 1, one step on)"), A.Runner.Id, A.Runner.Frame));

		// the same way tapped twice within ten frames: a quick step
		Begin(0, 0);
		M.Step(SD2Pad::Right, SD2Pad::Right);
		for (int32 i = 0; i < 3; ++i) M.Step();
		M.Step(SD2Pad::Right, SD2Pad::Right);
		Check((uint32)(A.Runner.Id - 0x4A) < 4, FString::Printf(TEXT("locomotion: the same way tapped twice -> %x (quick step 0x4A..0x4D)"), A.Runner.Id));

		// Triangle + down at (4746, 362): facing 0, then z -160 a frame
		Begin(4746, 362);
		M.Step(SD2Pad::Down | SD2Pad::Triangle, SD2Pad::Triangle);
		Check(A.Runner.Id == 0x32 && A.Loco.Facing == 0, FString::Printf(TEXT("locomotion: run started, motion %x facing %d"), A.Runner.Id, A.Loco.Facing));
		const int32 Z0 = A.Loco.Z;
		M.Step(SD2Pad::Down);
		Check(A.Loco.X == 4746 && A.Loco.Z == Z0 - 160, FString::Printf(TEXT("locomotion: run step (%d, %d) from z %d, recorded (0, -160)"), A.Loco.X - 4746, A.Loco.Z - Z0, Z0));

		// a run at facing -2559 from (4736, -6241): (4623, -6128), (4510, -6015)
		Begin(4736, -6241);
		A.StartPlain(0x32);
		A.Loco.Facing = -2559;
		A.Loco.RunLock = 15;
		M.Step();
		Check(A.Loco.X == 4623 && A.Loco.Z == -6128, FString::Printf(TEXT("locomotion: diagonal run (%d, %d), recorded (4623, -6128)"), A.Loco.X, A.Loco.Z));
		M.Step();
		Check(A.Loco.X == 4510 && A.Loco.Z == -6015, FString::Printf(TEXT("locomotion: diagonal run (%d, %d), recorded (4510, -6015)"), A.Loco.X, A.Loco.Z));

		// Triangle during the 15 frames' lock waits and stops the run when the lock is over
		Begin(4746, 3000);
		M.Step(SD2Pad::Down | SD2Pad::Triangle, SD2Pad::Triangle);
		M.Step();
		M.Step(SD2Pad::Triangle, SD2Pad::Triangle);
		int32 Frames = 0;
		while (A.Runner.Id == 0x32 && A.Runner.Var != 2 && Frames < 40)
		{
			M.Step();
			++Frames;
		}
		Check(Frames == 13 && A.Runner.Id == 0x32, FString::Printf(TEXT("locomotion: the stop asked for early comes after %d more frames (13), motion %x"), Frames, A.Runner.Id));

		// angles: +x is 3072 (-0x400 - ratan2(0, dx)), +z 2048
		Check((FSD2Locomotion::AngleToward(0, 0, 1000, 0) & 0xFFF) == 3072 && (FSD2Locomotion::AngleToward(0, 0, 0, 1000) & 0xFFF) == 2048,
			TEXT("locomotion: the angles toward +x and +z"));
		Check(FSD2Locomotion::TurnToward(0, 1000, 0x180) == 0x180 && FSD2Locomotion::TurnToward(100, 4000, 0x180) == 4000
			&& FSD2Locomotion::TurnToward(100, 3000, 0x180) == 4096 + 100 - 0x180, TEXT("locomotion: turning, the short way and across 0"));
	}
