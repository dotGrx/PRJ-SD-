// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Story/SD2ScenePlay.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Wrestler/SD2Fighter.h"

namespace
{
	/** the tracks of a part's motion: a man's body (track 0 of variant 0), his things (variants 1 and 2), the cameras */
	constexpr int32 FirstCamera = 50;
	constexpr int32 FarCamera = 2;

	/** a window has opened (800cb9b4) */
	constexpr int32 WindowTicks = 16;

	int32 ReadU16(const uint8* P) { return P[0] | (P[1] << 8); }

	int32 WholeY(const FVector& V) { return FMath::RoundToInt32(V.Y); }
}

// ------------------------------------------------------------------------------------------ a thing

FSD2SceneProp::FSD2SceneProp()
{
	Flags = BaseFlags = SD2Flags::Solid | SD2Flags::NoCollide;
	Runner.Pose.MakeOneBone();
}

void FSD2SceneProp::Begin(FSD2ScenePlay& InPlay, FSD2Fighter& Owner, int32 Motion, int32 Track, int32 Person)
{
	Play = &InPlay;
	Carrier = &Owner;
	Runner.Pose.BodyScale = Size;
	bSeen = FSD2MotionLibrary::Get().Exists(Motion, Track, Person);
	if (bSeen)
	{
		Runner.Start(Motion, Track, Person);
		AttachBone = INDEX_NONE;
	}
	X = Owner.Loco.X;
	Y = Owner.AnchorY;
	Z = Owner.Loco.Z;
	Facing = Owner.Loco.Facing;
	Runner.Pose.Step();
	Pose();
}

void FSD2SceneProp::Step(int32 MatY)
{
	Y = Location == SD2Location::Ring ? MatY : 0;
	Runner.Tick(this);
	Pose();
}

void FSD2SceneProp::Pose()
{
	UpdateModel();
	if (Size != 0x1000)
	{
		ModelR = FSD2MotionPose::Scaled(ModelR, Size);
	}
}

bool FSD2SceneProp::HandleMotionEvents(const uint8* Events, int32 Length)
{
	for (int32 P = 0; P < Length; P += EventLength(Events[P]))
	{
		const uint8* E = Events + P;
		if (P + EventLength(*E) > Length)
		{
			break;
		}
		if (*E >= 0xC0)
		{
			Play->PlaySound(*E - 0xC0, Location != SD2Location::Ring);
			continue;
		}
		switch (*E)
		{
		case 0x01:
			Runner.Frame = E[1];
			return false;
		case 0x0A:
			Runner.Frame = ReadU16(E + 1);
			return false;
		case 0x03: case 0x31:
			Runner.Start(ReadU16(E + 1), 0, 0);
			AttachBone = INDEX_NONE;
			Play->OnStarted(Runner.Id);
			return false;
		case 0x5A:
			Runner.Var = E[1];
			Runner.Frame = 0;
			return false;
		case 0x06:
			AttachBone = E[1] == 0xFE ? INDEX_NONE : E[1];
			break;
		case 0xB0:
			if ((E[1] & 0xF) == 0)
			{
				Record = E[1] >> 4;                        // 800c005c: which of its shapes it shows
			}
			break;
		case 0xB1:
			Record = 0;
			break;
		default:
			break;
		}
	}
	return true;
}

// ------------------------------------------------------------------------------------------ the scene

FSD2ScenePlay::FSD2ScenePlay(const FSD2SceneCast& InCast, const USD2StoryData& InLook, TConstArrayView<FSD2Fighter*> InMen,
	TConstArrayView<FSD2SceneProp*> InProps, FSD2RingSim* InRing)
	: Box(InLook.Text, InLook.Question)
	, Cast(InCast)
	, Look(InLook)
	, Props(InProps)
	, Ring(InRing)
{
	const FSD2StagingRow& S = *Cast.Staging;
	Camera = S.Camera == ESD2SceneCamera::Far ? FarCamera : S.Camera == ESD2SceneCamera::Drawn && Cast.bSecondCamera ? 1 : 0;
	Wipes.Add({ Cast.Opening });
	for (const FSD2SceneChange& C : S.Changes)
	{
		if (C.Tick == 0 && !C.bClears)
		{
			Wipes.Add({ C.Wipe });
		}
	}
	for (int32 i = 0; i < FMath::Min(InMen.Num(), FSD2SceneCast::NumPeople); ++i)
	{
		Men[i] = InMen[i];
		if (Men[i])
		{
			Men[i]->Ring = Ring;
			Men[i]->OnStoryEvent = [this, Man = Men[i]](const uint8* Event) { return OnMansEvent(*Man, Event); };
		}
	}
	for (FSD2SceneProp* P : Props)
	{
		if (P)
		{
			P->Location = Cast.bInTheRing ? SD2Location::Ring : SD2Location::Backstage;
		}
	}
	if (HasParts())
	{
		Begin(true);
	}
	else
	{
		Closing = Look.ClosingTicks;
	}
}

FSD2ScenePlay::~FSD2ScenePlay()
{
	for (FSD2Fighter* Man : Men)
	{
		if (Man)
		{
			Man->OnStoryEvent = nullptr;
			Man->bHoldsTheRopes = false;
		}
	}
}

void FSD2ScenePlay::Enter(FSD2Fighter& Man, const USD2WrestlerData& Who, const FSD2Costume& Costume)
{
	Man.SetCharacter(Who, &Costume);
	FMemory::Memzero(Man.PartAvailable, sizeof(Man.PartAvailable));
	for (const FSD2BodyPartMesh& P : Costume.Parts)
	{
		Man.PartAvailable[(int32)P.Part] |= 1u << P.Shape;
	}
	Man.EnterStage(true);
}

int32 FSD2ScenePlay::NumParts() const
{
	return FMath::Min(Cast.Staging->Parts.Num(), FSD2SceneCast::NumParts);
}

void FSD2ScenePlay::Say(FName What)
{
	if (Look.Sounds.Contains(What))
	{
		Cues.Says.Add(What);
	}
}

void FSD2ScenePlay::PlaySound(int32 Number, bool bHardFloor)
{
	const int32* Harder = bHardFloor ? Look.OnHardFloor.Find(Number) : nullptr;
	Number = Harder ? *Harder : Number;
	const bool bCrowd = Number >= Look.CrowdSounds.X && Number <= Look.CrowdSounds.Y;
	Cues.Sounds.Add({ Number, bCrowd ? Look.CrowdVolume : Look.MotionVolume });
}

void FSD2ScenePlay::OnStarted(int32 Motion)
{
	bIdle |= Motion < Cast.Staging->FirstMotion;
}

void FSD2ScenePlay::Begin(bool bFirst)
{
	// EventInit 800a6f48, SceneTick 800a7898. There is no way from the last part's places to these: another picture
	const FSD2StagingRow& S = *Cast.Staging;
	const FSD2ScenePart& P = S.Parts[Part];
	const int32 Motion = S.FirstMotion + Part;
	const bool bLast = Part + 1 >= NumParts() && S.Fight == ESD2SceneFight::None;
	for (int32 i = 0; i < FSD2SceneCast::NumPeople; ++i)
	{
		FSD2Fighter* Man = Men[i];
		if (!Man || !P.Places.IsValidIndex(i))
		{
			continue;
		}
		const FSD2ScenePlace& Place = P.Places[i];
		Man->bHoldsTheRopes = bLast;
		// (only that far to one side: SD2 compares the numbers with their signs)
		const bool bOnTheMat = Cast.bInTheRing && Place.At.X < Look.Stage.RingReach && Place.At.Z < Look.Stage.RingReach;
		Man->BeginStoryPart(Motion, i, Place.At, Place.Facing, bOnTheMat);
		bSeen[i] = true;
	}
	if (!bFirst)
	{
		Say(Cast.Says[Part]);
	}
	Box.Set(Cast.Lines[Part], P.bAsks);

	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	if (!Lib.Exists(Motion, 0, FirstCamera + Camera))
	{
		Camera = Camera == FarCamera && Cast.bSecondInsteadOfFar ? 1 : 0;
	}
	const FSD2ScenePlace First = P.Places.Num() > 0 ? P.Places[0] : FSD2ScenePlace();
	const bool bFromTheMat = Cast.bInTheRing && FMath::Abs(First.At.X) < Look.Stage.RingReach && FMath::Abs(First.At.Z) < Look.Stage.RingReach;
	Path = FSD2CameraPath();
	PathFrame = 0;
	bPathDone = false;
	CameraMotion = Motion;
	CameraY = First.At.Y + (bFromTheMat ? SD2::MatY : 0);
	CameraBase = FIntVector(First.At.X, CameraY, First.At.Z);
	CameraFacing = First.Facing;

	for (int32 i = 0; i < Props.Num(); ++i)
	{
		const FSD2SceneItem& Item = S.Items[i];
		if (Props[i] && Men[Item.Person])
		{
			Props[i]->Begin(*this, *Men[Item.Person], Motion, Item.Place + 1, Item.Person);
		}
	}
	bIdle = false;
	Cues.bNewPart = true;
}

int32 FSD2ScenePlay::HeightOf(int32 Person) const
{
	return Men[Person] ? WholeY(Men[Person]->BoneT[0]) : Look.Stage.Seen.X - 1;
}

bool FSD2ScenePlay::IsHidden(int32 Height) const
{
	return Height < Look.Stage.Seen.X || Height > Look.Stage.Seen.Y;
}

bool FSD2ScenePlay::Advance()
{
	const FSD2StagingRow& S = *Cast.Staging;
	++Clock;
	for (int32 i = 0; i < FSD2SceneCast::NumPeople; ++i)
	{
		bSeen[i] = Men[i] && !IsHidden(HeightOf(i));
	}
	if (Part == 0 && Clock == Look.FirstSoundAt)
	{
		Say(Cast.Says[0]);
	}
	for (const FSD2SceneChange& C : S.Changes)
	{
		if (Part == 0 && C.Tick == Clock)
		{
			if (C.bClears)
			{
				Wipes.Reset();
			}
			else
			{
				Wipes.Add({ C.Wipe });
			}
			Cues.Music = C.Music;
		}
	}

	bool bRuns = false;
	for (const FSD2Fighter* Man : Men)
	{
		if (Man)
		{
			bIdle |= Man->Runner.Id < S.FirstMotion;
			bRuns |= Man->Runner.Id >= S.FirstMotion && !Man->Runner.IsPastEnd();
		}
	}
	const bool bOver = bIdle && !bRuns;
	const bool bStuck = !bIdle && !bRuns && Box.State == FSD2SceneBox::EState::Shut && Box.Delay == 0
		&& !Props.ContainsByPredicate([](const FSD2SceneProp* P) { return P && !P->Runner.IsPastEnd(); });
	bIdle = false;
	if (bOver)
	{
		bNext = Box.State != FSD2SceneBox::EState::Open;
		bIdle = !bNext;                                              // the text is still to be read
	}
	bNext |= bStuck;                                                 // everything has ended and no track says so: SD2 would wait forever
	if (S.bEndsWithItsText && Part + 1 >= NumParts() && Box.State == FSD2SceneBox::EState::Shut && Clock > Look.Text.EndsNotBefore)
	{
		bNext = true;
	}
	int32 Coming = Part + 1;
	if (Box.Answer != INDEX_NONE)
	{
		Answer = Box.Answer + 1;
		Coming = S.FirstAnswer + Box.Answer;
		AfterAnswer = 1;
		Box.Answer = INDEX_NONE;
		bNext = true;
	}
	if (!bNext)
	{
		return true;
	}
	bNext = false;
	Clock = 0;
	Part = Coming;
	if (AfterAnswer == 0 && Part < NumParts() && S.Parts[Part].bAsks && Cast.Lines[Part].IsEmpty())
	{
		// SD2 would wait forever for the answer to a question that is not there: the first one's part follows at once
		Answer = 1;
		Part = S.FirstAnswer;
		AfterAnswer = 1;
	}
	if (Part >= NumParts() || AfterAnswer == 2)
	{
		return false;
	}
	if (AfterAnswer == 1)
	{
		AfterAnswer = 2;
	}
	Begin(false);
	return true;
}

bool FSD2ScenePlay::Tick(uint16 Pressed)
{
	Cues = FSD2SceneCues();
	bCut = false;
	if (Closing == INDEX_NONE && !Advance())
	{
		Closing = 0;
		Wipes.Add({ ESD2SceneWipe::ToBlack });
		Cues.bFades = true;
	}
	if (Closing != INDEX_NONE && ++Closing > Look.ClosingTicks)
	{
		Closing = Look.ClosingTicks;
		return false;
	}

	for (FSD2Fighter* Man : Men)
	{
		if (Man)
		{
			Man->StoryThink();
		}
	}
	for (FSD2SceneProp* P : Props)
	{
		if (P)
		{
			P->Step(SD2::MatY + (Ring ? Ring->MatOffset : 0));        // where the mat was a tick ago
		}
	}
	FollowCamera();
	Box.Tick(Pressed, [this](int32 Sound) { Cues.Sounds.Add({ Sound, Look.MotionVolume }); });
	for (FWipe& W : Wipes)
	{
		++W.Clock;
	}
	for (int32 i = 0; i < FSD2SceneCast::NumPeople; ++i)
	{
		if (Men[i] && bSeen[i])
		{
			Men[i]->ResolveParts();
		}
	}
	Box.Grow();
	Wipes.RemoveAll([](const FWipe& W)
	{
		return W.Clock > WindowTicks && (W.Kind == ESD2SceneWipe::FromTheCorner || W.Kind == ESD2SceneWipe::FromTheMiddle);      // wide open
	});
	Cues.bNewPart |= Ticks == 0;
	bCut |= Cues.bNewPart;
	++Ticks;
	return true;
}

bool FSD2ScenePlay::OnMansEvent(FSD2Fighter& Man, const uint8* Event)
{
	// 800c81b0: what a motion does here is not all the same as in a match. true: it is done
	const bool bOnTheMat = Man.Location == SD2Location::Ring;
	const uint8 Op = Event[0];
	if (Op >= 0xC0)
	{
		PlaySound(Op - 0xC0, !bOnTheMat);
		return true;
	}
	switch (Op)
	{
	case 0x25:
		if (const FName* Voice = Look.Voices.Find(Event[1]))
		{
			Say(*Voice);
		}
		return true;
	case 0x64: case 0x65: case 0x66: case 0x67:
		if (Ring && bOnTheMat)
		{
			Ring->CameraFlash(Op - 0x64);
		}
		return true;
	case 0x50:
		return true;
	case 0x51:
		return Event[1] != 0x1A && Event[1] != 0x19;                 // (his root at the height the key says: his pose knows)
	default:
		return false;
	}
}

void FSD2ScenePlay::CameraToHeightOf(int32 Who)
{
	// 800b2aa4. 0: back again. Whoever is not seen at the moment has somebody else stand in for him
	CameraBase.Y = CameraY;
	if (Who == 0)
	{
		return;
	}
	int32 Person = (Who - 1) & 3;
	if (IsHidden(HeightOf(Person)))
	{
		if (Men[Who & 3])
		{
			Person = Who & 3;
		}
		if (IsHidden(HeightOf(Person)) && Men[(Person + 1) & 3])
		{
			Person = (Person + 1) & 3;
		}
	}
	if (Men[Person])
	{
		const FSD2SceneStage& Rule = Look.Stage;
		const int32 Taller = (Men[Person]->BodyScale * Rule.Height >> 12) - Rule.Height;
		CameraBase.Y -= Taller * (Taller > 0 ? Rule.ForTaller : Rule.ForShorter);
	}
}

void FSD2ScenePlay::FollowCamera()
{
	// 800b2904: once its track has ended it stands. (The part of a third answer, a few ticks long, can have no track at all: SD2 looks out of the
	// first one's place then, here the picture stays as it was)
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	const int32 Frames = Lib.NumFrames(CameraMotion, 0, FirstCamera + Camera);
	if (bPathDone || Frames == 0)
	{
		return;
	}
	int32 Length = 0;
	const uint8* Keys = PathFrame < Frames ? Lib.GetFrame(CameraMotion, 0, FirstCamera + Camera, PathFrame++, Length) : nullptr;
	// S2: a key that lasts 128 ticks or more begins like a command. SD2 takes it for one and the camera stays where it is; a command has 1 to 3 bytes
	constexpr int32 KeyLength = 10, LongestCommand = 3;
	const bool bLongKey = Keys && Length >= KeyLength && (Keys[0] & 0x7F) > LongestCommand && !SD2::HasOriginalFaults();
	if (Keys && Length > 0 && (Keys[0] & 0x80) && !bLongKey)
	{
		const int32 Commands = (Keys[0] & 0x7F) + 1;
		if (Length > 2 && Keys[1] == 0x01)
		{
			CameraToHeightOf(Keys[2]);
		}
		Keys = Length > Commands ? Keys + Commands : nullptr;
		Length -= Commands;
	}
	bCut |= Path.Follow(Keys, Length);
	View = Path.ViewFrom(FVector(CameraBase), CameraFacing);
	bPathDone = PathFrame >= Frames;
}
