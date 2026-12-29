// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Match/SD2MatchView.h"
#include "SD2/Story/SD2SceneBox.h"
#include "SD2/Story/SD2SceneCast.h"

class USD2WrestlerData;
struct FSD2Costume;
struct FSD2Fighter;
struct FSD2RingSim;
struct FSD2ScenePlay;

/** Something that belongs to a person of a scene (EXE/0011 800c0084): one bone on a track of its own, on its owner's place, on one of his bones
 *  or where he stood when it left him. */
struct PRJSD_API FSD2SceneProp : public FSD2Prop
{
	FSD2SceneProp();

	/** a part begins: it has this track of the part's motion, or none and is not seen */
	void Begin(FSD2ScenePlay& InPlay, FSD2Fighter& Owner, int32 Motion, int32 Track, int32 Person);
	/** a tick, after its owner's. MatY: where the mat is, it goes up and down with it */
	void Step(int32 MatY);

	virtual bool HandleMotionEvents(const uint8* Events, int32 Length) override;
	/** the scene moves it */
	virtual void GameFrame(const TArray<FSD2Fighter*>& Men) override {}

	/** 4.12: the thing's own size, whoever has it */
	int32 Size = 0x1000;
	bool bSeen = false;

private:

	void Pose();

	FSD2ScenePlay* Play = nullptr;
};

/** What one tick of a scene starts. */
struct PRJSD_API FSD2SceneCues
{
	/** sounds of the bank (127 = as loud as they can be) */
	TArray<FSD2SoundCue> Sounds;
	/** songs and voices, names in USD2StoryData::Sounds */
	TArray<FName> Says;
	/** the music is as loud as this from now on */
	TOptional<float> Music;
	/** the scene is over: its song fades out */
	bool bFades = false;
	/** a part begins: another picture, nothing slides into it */
	bool bNewPart = false;
};

/**
 *  A scene of the season's stories, tick by tick, 30 a second (the program EXE/0011, RE/event_scene_findings.md): its people play the tracks of its
 *  parts, things move with them, a camera follows its own track, a box with the text opens and shuts, and whoever is asked answers. A part is over
 *  when all tracks have ended and the box is not open.
 *  It has no actors: they belong to whoever shows it (ASD2SceneGameMode) or to a test (Tests/SD2StoryTests.inl).
 */
struct PRJSD_API FSD2ScenePlay
{
	/** Men: one for each of the cast's people, Props: one for each of the staging's items; null = it is not there. They have to outlive the play.
	 *  Ring: null = there is none */
	FSD2ScenePlay(const FSD2SceneCast& InCast, const USD2StoryData& InLook, TConstArrayView<FSD2Fighter*> InMen,
		TConstArrayView<FSD2SceneProp*> InProps, FSD2RingSim* InRing);
	~FSD2ScenePlay();
	UE_NONCOPYABLE(FSD2ScenePlay);

	/** makes a man one of a scene: his values, and which shapes of face and hands his body has */
	static void Enter(FSD2Fighter& Man, const USD2WrestlerData& Who, const FSD2Costume& Costume);

	/** the scene goes on; the ring's own tick comes after it. Pressed: the buttons of whoever is asked. false: it is over, nothing has happened */
	bool Tick(uint16 Pressed);

	/** is there anything to see at all? Two of SD2's scenes have nobody in them and no part */
	bool HasParts() const { return NumParts() > 0; }

	/** the answer to its question: 1 is the first one, 0 = nobody has answered yet, or nothing was asked */
	int32 GetAnswer() const { return Answer; }

	struct FWipe
	{
		ESD2SceneWipe Kind = ESD2SceneWipe::FromBlack;
		int32 Clock = 0;
	};

	// ---- what this tick shows
	int32 Part = 0;
	/** ticks of the part, and of the whole scene */
	int32 Clock = 0;
	int32 Ticks = 0;
	FSD2SceneCues Cues;
	FSD2SceneBox Box;
	TArray<FWipe> Wipes;
	/** world -> view, and whether it shows something else than a moment ago */
	SD2::FFixedMatrix View;
	bool bCut = false;
	/** the camera's track: 0 to 2 */
	int32 Camera = 0;
	bool IsSeen(int32 Person) const { return bSeen[Person]; }
	FSD2Fighter* GetMan(int32 Person) const { return Men[Person]; }
	FSD2SceneProp* GetProp(int32 Item) const { return Props[Item]; }
	int32 NumProps() const { return Props.Num(); }

	// ---- for the people and the things in it
	void PlaySound(int32 Number, bool bHardFloor);
	/** somebody has nothing to do any more: he went on to a motion that is not one of the scene's */
	void OnStarted(int32 Motion);

private:

	int32 NumParts() const;
	void Begin(bool bFirst);
	void Say(FName What);
	/** FUN_800a7898: does the part go on? false: the scene is over */
	bool Advance();
	bool OnMansEvent(FSD2Fighter& Man, const uint8* Event);
	void FollowCamera();
	/** a camera's command: it goes up or down with the size of whoever it is to look at */
	void CameraToHeightOf(int32 Who);
	int32 HeightOf(int32 Person) const;
	bool IsHidden(int32 Height) const;

	FSD2SceneCast Cast;
	const USD2StoryData& Look;
	FSD2Fighter* Men[FSD2SceneCast::NumPeople] = {};
	TArray<FSD2SceneProp*> Props;
	FSD2RingSim* Ring = nullptr;

	bool bSeen[FSD2SceneCast::NumPeople] = {};
	/** all tracks have ended while the box was still open: the next part waits for it */
	bool bIdle = false;
	bool bNext = false;
	int32 Answer = 0;
	/** 0: nothing answered, 1: the answer's part comes, 2: it is on */
	int32 AfterAnswer = 0;
	/** ticks since the end, -1: it goes on */
	int32 Closing = INDEX_NONE;

	FSD2CameraPath Path;
	int32 CameraMotion = 0;
	int32 PathFrame = 0;
	bool bPathDone = false;
	FIntVector CameraBase = FIntVector::ZeroValue;
	int32 CameraY = 0;
	int32 CameraFacing = 0;
};
