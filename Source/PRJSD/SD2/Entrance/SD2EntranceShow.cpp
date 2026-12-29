// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Entrance/SD2EntranceShow.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "SD2/Arena/SD2Venue.h"
#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Core/SD2FilmTexture.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Entrance/SD2EntranceProp.h"
#include "SD2/Match/SD2MatchCamera.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectIterator.h"

USD2EntranceShow::USD2EntranceShow()
{
	PrimaryComponentTick.bCanEverTick = false;                   // its owner drives it (Advance)
}

bool USD2EntranceShow::Start(TArray<FSD2EntranceAct>&& InActs, const FSD2EntranceStage& InStage)
{
	Library = USD2GameData::GetEntrances();
	Acts = MoveTemp(InActs);
	Stage = InStage;
	Camera = InStage.Camera;
	Venue = InStage.Venue;
	Player = Library ? Library->MoviePlayer.LoadSynchronous() : nullptr;
	Texture = Library ? Library->MovieTexture.LoadSynchronous() : nullptr;
	Backdrop = Library ? Library->Backdrop.LoadSynchronous() : nullptr;
	if (Acts.IsEmpty() || !Camera || !Player || !Backdrop)
	{
		return false;
	}
	FSD2FilmTexture::Prepare(Texture);
	LoadAhead();
	HideTheRest();
	Lights.Rng.Begin();
	Camera->SetForEntrances(true);
	Fade = 1.0f;
	if (!BeginFrom(0))
	{
		Finish();
		return false;
	}
	return true;
}

void USD2EntranceShow::LoadAhead()
{
	// (a manager is in no place of the match, so nobody else has loaded him)
	TArray<FSoftObjectPath> Assets;
	auto Want = [&Assets](const FSoftObjectPath& Path)
	{
		if (Path.IsValid())
		{
			Assets.AddUnique(Path);
		}
	};
	for (const FSD2EntranceAct& Act : Acts)
	{
		for (const FSD2EntranceMember& M : Act.Members)
		{
			if (const FSD2Costume* Costume = M.Wrestler->FindCostume(M.Role == ESD2MatchRole::Referee))
			{
				Want(Costume->FullBody.ToSoftObjectPath());
				Want(Costume->Body.ToSoftObjectPath());
				for (const FSD2BodyPartMesh& P : Costume->Parts)
				{
					Want(P.Mesh.ToSoftObjectPath());
				}
			}
		}
		for (const FSD2EntrancePropData& P : Act.Props)
		{
			Want(P.Mesh.ToSoftObjectPath());
		}
		if (Act.Movie)
		{
			Want(Act.Movie->Classic.Music.ToSoftObjectPath());
			Want(Act.Movie->Modern.Music.ToSoftObjectPath());
		}
	}
	Loading = Assets.Num() > 0 ? UAssetManager::GetStreamableManager().RequestAsyncLoad(Assets) : nullptr;
}

void USD2EntranceShow::HideTheRest()
{
	// the entrance program draws no arena: only who comes out, over the movie
	const UWorld* World = GetWorld();
	for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
	{
		if (It->GetWorld() == World && It->IsRegistered() && !It->bHiddenInGame)
		{
			It->SetHiddenInGame(true);
			Hidden.Add(*It);
		}
	}
}

// ------------------------------------------------------------------------------------------ an act

bool USD2EntranceShow::BeginFrom(int32 Index)
{
	for (; Index < Acts.Num(); ++Index)
	{
		if (BeginAct(Index))
		{
			return true;
		}
	}
	return false;
}

bool USD2EntranceShow::BeginAct(int32 Index)
{
	// FUN_800B0AC8
	const FSD2EntranceAct& Act = Acts[Index];
	ClearAct();
	FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Entrance);
	if (!FSD2MotionLibrary::Get().Exists(Act.Entrance->Motions[0], 0, 0))
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s has no motion %x"), *Act.Entrance->GetName(), Act.Entrance->Motions[0]);
		return false;
	}
	Current = Index;
	Tick = PartTick = Part = 0;
	bMoving = true;
	Accumulator = 0.0f;
	OutTime = -1.0f;
	bSkipped = false;
	Plate = Act.GetPlate();
	ShowMovieOf(Act);
	Lights.Begin(Library, Act.LightScript);
	MakeMen(Act);
	MakeProps(Act);
	Lights.StartEmitters(Act.Entrance->Motions[0]);

	// Black until it can really be shown (EXE/0000 clears VRAM to black before the first team, and every STR starts after a CD seek
	// on a black screen): first the 3D (the men's shaders and textures), then the movie, which opens only then - and its music with
	// its first frame (the XA audio is interleaved in the STR). The movie texture is cleared, as Bink leaves it untouched until it
	// has decoded a frame of the new movie
	FSD2FilmTexture::Clear(Texture);
	Curtain = ECurtain::WaitsForScene;
	CurtainTime = 0.0f;
	Gate.Close();
	Fade = 1.0f;
	UE_LOG(LogTemp, Display, TEXT("SD2: entrance %d of %d, %s; %s, %d frames, aspect %.3f, music %s, plate at %d"), Index + 1, Acts.Num(), *Act.Describe(),
		*Movie.File, Movie.LastFrame, Movie.Aspect, *Movie.Music.GetAssetName(), PlateFrame);
	// FUN_800B0FB0 draws a frame only after its tasks ran: the first picture is tick 1, the clip's first pose under its first shot
	Step();
	return true;
}

void USD2EntranceShow::ShowMovieOf(const FSD2EntranceAct& Act)
{
	// a modern movie replaces the STR one: the entrance still ends on the movie's last frame (its own length), with the edit's own
	// soundtrack
	const bool bModern = Act.Movie && TitantronStyle == ESD2TitantronStyle::Modern && Act.Movie->Modern.IsSet();
	Movie = !Act.Movie ? FSD2MovieFile() : bModern ? Act.Movie->Modern : Act.Movie->Classic;
	PlateFrame = Act.Movie ? Act.Movie->NamePlateFrame : 0;
	if (Movie.LastFrame <= 0)
	{
		Movie.LastFrame = Library->LongestFrames;
	}
	// SD2's STR movies keep their 4:3 frame (pillarboxed on a wide screen); a modern (16:9) movie fills the screen at any aspect:
	// scaled to cover it, the overflow cropped, centred
	UMaterialInstanceDynamic* Screen = UMaterialInstanceDynamic::Create(Backdrop, this);
	Screen->SetScalarParameterValue(TEXT("MovieAspect"), Movie.Aspect);
	Screen->SetScalarParameterValue(TEXT("MovieFill"), bModern ? 1.0f : 0.0f);
	Camera->SetBackdrop(Screen);
}

void USD2EntranceShow::MakeMen(const FSD2EntranceAct& Act)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 k = 0; k < Act.Members.Num(); ++k)
	{
		const FSD2EntranceMember& M = Act.Members[k];
		ASD2Wrestler* W = GetWorld()->SpawnActor<ASD2Wrestler>(ASD2Wrestler::StaticClass(), FTransform::Identity, Params);
		W->MeshYawOffset = Stage.MeshYawOffset;
		W->bDrivenByMatch = true;
		W->TickAfter(GetOwner());
		W->Setup(M.Wrestler, FIntVector::ZeroValue, 0, k, M.Role == ESD2MatchRole::Referee);
		FSD2Fighter& F = W->Fighter;
		F.SharedRng = &Lights.Rng;
		F.EnterStage(Act.Entrance->bOwnSize);
		F.OnMotionCamera = [this, W](int32 Id, int32 Var, int32 Shot) { Camera->OnMotionStart(&W->Fighter, Id, Var, Shot); };
		F.OnEntranceEvent = [this](uint8 Op, int32 Value) { OnTrackEvent(Op, Value); };
		F.OnSound = [W](int32 Id, int32) { USD2SoundSubsystem::PlayIn(W, Id, USD2SoundBank::Get().EntranceVolume); };       // FUN_800C0774
		Men.Add(W);
		// everybody plays his own track, the first one's brings the camera. A manager, or a woman whose tracks are others, starts again
		F.StartEntrancePart(Act.Entrance->Motions[0], k);
		if (M.OwnMotion || M.Track != k)
		{
			F.StartEntrancePart(M.OwnMotion ? M.OwnMotion : Act.Entrance->Motions[0], M.Track);
		}
		F.UpdateWorldBones();
		W->EndGameFrame();
		W->EndGameFrame();
		W->CutPresentation();
		W->PrestreamTextures(3.0f, true);
	}
}

void USD2EntranceShow::MakeProps(const FSD2EntranceAct& Act)
{
	// FUN_800B15A8, and the belts of the tag team champions
	for (const FSD2EntrancePropData& P : Act.Props)
	{
		ASD2EntrancePropActor* Prop = Men.IsValidIndex(P.Member) && !P.Mesh.IsNull()
			? ASD2EntrancePropActor::Spawn(GetWorld(), P.Mesh, *Men[P.Member], Act.Entrance->Motions[0], P.Track) : nullptr;
		if (Prop)
		{
			Props.Add(Prop);
		}
	}
}

void USD2EntranceShow::OnTrackEvent(uint8 Op, int32 Value)
{
	if (Op >= 0x64 && Op <= 0x67)
	{
		Lights.OnFlashEvent(Value);
	}
	else if (Op == 0x26)
	{
		Lights.OnTileEvent(Value);
	}
	else if (Op == 0x1B || Op == 0x1C)
	{
		Lights.OnFadeEvent(Op == 0x1B, Value);
	}
}

void USD2EntranceShow::ClearAct()
{
	// FUN_800B0EE0
	for (ASD2EntrancePropActor* P : Props)
	{
		if (IsValid(P))
		{
			P->Destroy();
		}
	}
	Props.Reset();
	for (ASD2Wrestler* W : Men)
	{
		if (IsValid(W))
		{
			W->Destroy();
		}
	}
	Men.Reset();
	PlateTicks = TileGrey = -1;
}

void USD2EntranceShow::StartPart(int32 Id)
{
	// everybody but a manager plays its first track. SD2 makes the lights of the FIRST part anew here, not the new part's
	const FSD2EntranceAct& Act = Acts[Current];
	for (int32 k = 0; k < Men.Num(); ++k)
	{
		if (!Act.Members[k].OwnMotion)
		{
			Men[k]->Fighter.StartEntrancePart(Id);
		}
	}
	Lights.StartEmitters(Act.Entrance->Motions[0]);
}

void USD2EntranceShow::Step()
{
	// FUN_800B0FB0, once per movie frame: the tasks, then the counters, the name plate, the next part
	const TArray<int32>& Motions = Acts[Current].Entrance->Motions;
	TileGrey = -1;
	if (bMoving)
	{
		for (ASD2Wrestler* W : Men)
		{
			W->Fighter.EntranceThink();
		}
		// the camera first (it reads only the logic): when it cuts - a new part's shot or a jump in its track, which the clips often
		// pair with moving the wrestler somewhere else - he is shown as he is this tick, not slid or blended over from the old shot
		Camera->GameFrame();
		const bool bCut = Camera->WasCut();
		for (ASD2Wrestler* W : Men)
		{
			if (bCut)
			{
				W->CutNextFrame();
			}
			W->EndGameFrame();
		}
		for (ASD2EntrancePropActor* P : Props)
		{
			P->EntranceStep(bCut);                                   // after its owner's frame (the bones it hangs on)
		}
		Lights.Tick(Men[0]->Fighter);
		TileGrey = Lights.TileGrey;
		if (Venue)
		{
			Venue->ApplyEntranceLights(Lights);
		}
	}
	++Tick;
	++PartTick;
	PlateTicks += PlateTicks >= 0 ? 1 : 0;
	if (Tick == PlateFrame)
	{
		PlateTicks = 0;
	}
	if (bMoving && Tick >= Library->LongestFrames)
	{
		bMoving = false;                                             // the movie may go on; nothing else moves
	}
	else if (bMoving && Motions.Num() > 1 && PartTick >= Library->PartFrames)
	{
		PartTick = 0;
		bMoving = Motions.IsValidIndex(++Part);
		if (bMoving)
		{
			StartPart(Motions[Part]);
		}
	}
	// the movie's last frame, or Start
	const bool bStart = Stage.TakePads && (Stage.TakePads() & SD2Pad::Start);
	if (Curtain == ECurtain::Open && (Tick >= Movie.LastFrame || bStart))
	{
		EndAct(bStart);
	}
}

void USD2EntranceShow::EndAct(bool bInSkipped)
{
	// CdlPause: the stream stops - its music at once, while its last picture stays up (FUN_800A3668 copies the shown frame into the
	// draw buffer and fades that), so the movie is held on its frame and closed once the screen is black
	Player->Pause();
	if (Music)
	{
		Music->Stop();
		Music = nullptr;
	}
	OutTime = 0.0f;
	bSkipped = bInSkipped;
	PlateTicks = -1;
	if (Current + 1 >= Acts.Num())
	{
		FSD2SceneGate::Prestream(*GetWorld());                       // the arena's textures load under the fade
	}
}

// ------------------------------------------------------------------------------------------ the clock

bool USD2EntranceShow::Advance(float DeltaSeconds, bool bPaused)
{
	Gate.Frame();
	if (!IsRunning())
	{
		return false;
	}
	constexpr float StepSeconds = 1.0f / USD2EntranceLibrary::FramesPerSecond;
	if (Curtain != ECurtain::Open)
	{
		if (!bPaused)
		{
			TickCurtain(DeltaSeconds);
		}
		PresentAll(0.0f);                                            // the clock runs from the frame after the curtain's
		return true;
	}
	if (bPaused != bMoviePaused && OutTime < 0.0f)
	{
		bMoviePaused = bPaused;
		if (bPaused)
		{
			Player->Pause();
		}
		else
		{
			Player->Play();
		}
		if (Music)
		{
			Music->SetPaused(bPaused);
		}
	}
	const float Dt = bPaused ? 0.0f : FMath::Min(DeltaSeconds, Stage.LongestFrame);
	if (OutTime < 0.0f)
	{
		// the fade in from the black curtain: fast at first, settling into the picture
		FadeInLeft = FMath::Max(0.0f, FadeInLeft - Dt);
		Fade = FadeInSeconds > 0.0f ? FMath::Square(FadeInLeft / FadeInSeconds) : 0.0f;
		Accumulator += Dt;
		for (int32 Steps = 0; Accumulator >= StepSeconds && Steps < Stage.MostSteps && OutTime < 0.0f; ++Steps)
		{
			Accumulator -= StepSeconds;
			Step();
		}
		Accumulator = FMath::Fmod(Accumulator, StepSeconds);         // (a backlog is dropped)
		if (!bPaused && OutTime < 0.0f)
		{
			KeepMovieInTime();
		}
	}
	else if (!TickOut(Dt))
	{
		Finish();
		return false;
	}
	PresentAll(Curtain != ECurtain::Open ? 0.0f : OutTime < 0.0f ? Accumulator / StepSeconds : 1.0f);
	return true;
}

void USD2EntranceShow::TickCurtain(float DeltaSeconds)
{
	// black until this act is ready, then a cut to its first frame: tick 1 (made in BeginAct) over the movie's first picture, the
	// music with it. Neither is waited for forever
	constexpr float LongestForTheScene = 2.0f, LongestForTheMovie = 1.5f;
	CurtainTime += DeltaSeconds;
	if (Stage.TakePads)
	{
		Stage.TakePads();                                            // the pads count from the movie's start
	}
	if (Curtain == ECurtain::WaitsForScene)
	{
		const bool bReady = Gate.IsOpen();
		if (bReady || CurtainTime >= LongestForTheScene)
		{
			UE_LOG(LogTemp, Display, TEXT("SD2: entrance 3D %s after %.2f s, opening the movie"), bReady ? TEXT("ready") : TEXT("timed out"), CurtainTime);
			Curtain = ECurtain::WaitsForMovie;
			CurtainTime = 0.0f;
			OpenMovie();
		}
		return;
	}
	// Bink draws a frame into the texture only once it has decoded one (FBinkTextures::Draw skips the pass while TextureDrawFrame is 0)
	// and its frame number moves on only after that: frame 2 = the first one is on the texture
	const float Fps = FMath::Max(Player->GetFrameRate(), 1.0f);
	const double Played = Player->GetTime().GetTotalSeconds();
	const bool bDrawn = Player->IsInitialized() && Played >= 1.5 / Fps;
	if (!bDrawn && !bMovieFailed && CurtainTime < LongestForTheMovie)
	{
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: entrance movie %s after %.2f s (movie at %.3f s)"), bDrawn ? TEXT("on screen") : TEXT("not ready"), CurtainTime, Played);
	Curtain = ECurtain::Open;
	FadeInLeft = FadeInSeconds;
	Fade = FadeInLeft > 0.0f ? 1.0f : 0.0f;
	// Bink has played on for a frame or two by now: the clock (and the music) start where the movie is, so that KeepMovieInTime does
	// not take it back to its start
	Accumulator = FMath::Clamp(bDrawn ? float(Played - 1.0 / Fps) : 0.0f, 0.0f, 0.99f / USD2EntranceLibrary::FramesPerSecond);
	if (USoundBase* Song = Movie.Music.LoadSynchronous())
	{
		Music = UGameplayStatics::SpawnSound2D(this, Song, Stage.MusicVolume, 1.0f, Accumulator);
	}
}

void USD2EntranceShow::OpenMovie()
{
	// (Bink: an absolute path, as a relative URL is taken relative to Content/; plays once from the first frame)
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies") / Movie.File);
	Player->Looping = false;
	Player->StartImmediately = true;
	bMoviePaused = false;
	bMovieFailed = Movie.File.IsEmpty() || !Player->OpenUrl(Path);
	if (bMovieFailed)
	{
		UE_LOG(LogTemp, Warning, TEXT("SD2: entrance movie %s did not open"), *Path);
	}
}

void USD2EntranceShow::KeepMovieInTime()
{
	// the show's clock drives the movie: Bink runs on its own clock and falls behind through a hitch that the show's clock drops, so it
	// is put back on the tick when it drifts (more than ~2 STR frames)
	if (!Player->IsPlaying() || Player->IsGotoing())
	{
		return;
	}
	// (tick 1 is shown with movie frame 0; Bink's frame number is 1-based: GetTime() is the end of the frame on show)
	const double Want = (Tick - 1) / USD2EntranceLibrary::FramesPerSecond + Accumulator;
	const double Have = Player->GetTime().GetTotalSeconds() - 1.0 / FMath::Max(Player->GetFrameRate(), 1.0f);
	if (FMath::Abs(Have - Want) > 0.15)
	{
		Player->Seek(FTimespan::FromSeconds(Want));
	}
}

bool USD2EntranceShow::TickOut(float DeltaSeconds)
{
	// some vsyncs on the last picture, then FUN_800A3668(30): each vsync a 50 % blend of (8,8,8) over the draw buffer (both buffers
	// hold the last frame), so after vsync v the shown buffer has been halved ceil(v / 2) times; then both are black
	OutTime += DeltaSeconds;
	const float Hold = (bSkipped ? Library->HoldWhenSkipped : Library->HoldAtTheEnd) / 60.0f;
	const int32 Vsync = OutTime < Hold ? 0 : FMath::Min(FMath::FloorToInt((OutTime - Hold) * 60.0f) + 1, Library->FadeOut);
	Fade = 1.0f - FMath::Pow(0.5f, (float)((Vsync + 1) / 2));
	if (OutTime < Hold + (Library->FadeOut + 1) / 60.0f)
	{
		return true;
	}
	Fade = 1.0f;
	CloseMovie();
	return BeginFrom(Current + 1);
}

void USD2EntranceShow::PresentAll(float Alpha)
{
	Camera->Present(Alpha);
	for (ASD2Wrestler* W : Men)
	{
		W->Present(Alpha);
	}
	for (ASD2EntrancePropActor* P : Props)
	{
		P->EntrancePresent(Alpha);
	}
}

// ------------------------------------------------------------------------------------------ the end

void USD2EntranceShow::CloseMovie()
{
	if (Player)
	{
		Player->CloseUrl();
	}
	FSD2FilmTexture::Clear(Texture);
}

void USD2EntranceShow::Finish()
{
	// back to the match: its wrestlers have waited at their places
	ClearAct();
	CloseMovie();
	for (const TWeakObjectPtr<UPrimitiveComponent>& C : Hidden)
	{
		if (C.IsValid())
		{
			C->SetHiddenInGame(false);
		}
	}
	Hidden.Reset();
	FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Match);
	if (Venue)
	{
		Venue->EndEntranceLights();
	}
	if (Camera)
	{
		Camera->SetForEntrances(false);
		Camera->SetBackdrop(nullptr);
	}
	Loading.Reset();
	Acts.Reset();
	Current = INDEX_NONE;
	Curtain = ECurtain::Open;
	OutTime = -1.0f;
}

void USD2EntranceShow::EndPlay(const EEndPlayReason::Type Reason)
{
	if (IsRunning())
	{
		// (the level goes, and everybody in it; the player and the motion bank do not)
		CloseMovie();
		FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Match);
		Current = INDEX_NONE;
	}
	Super::EndPlay(Reason);
}

FString USD2EntranceShow::GetDebugState() const
{
	const double Film = Player ? Player->GetTime().GetTotalSeconds() * Player->GetFrameRate() : 0.0;
	return !IsRunning() ? FString(TEXT("not running")) : FString::Printf(TEXT("act %d of %d part %d tick %d film %.0f flash %d plate %d fade %.2f%s%s | %s"), Current + 1,
		Acts.Num(), Part, Tick, Film, Lights.GetNextFlash(), PlateTicks, Fade, Curtain != ECurtain::Open ? TEXT(" curtain") : TEXT(""), OutTime >= 0.0f ? TEXT(" out") : TEXT(""),
		*Acts[Current].Describe());
}
