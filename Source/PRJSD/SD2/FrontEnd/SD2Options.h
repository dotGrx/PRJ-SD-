// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/FrontEnd/SD2RulesScreen.h"
#include "SD2/FrontEnd/SD2SavesPage.h"
#include "SD2/FrontEnd/SD2VideoPage.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2Options.generated.h"

class FSD2MenuHeaderObj;
class FSD2MenuIris;
class USD2MovieWidget;
class USD2SaveSubsystem;
struct FStreamableHandle;

/**
 *  OPTIONS (EXE/0010, RE/options_findings.md; FUN_800a297c is its main loop, FUN_800a817c the column of words): a star opens, the name is
 *  written up the left side, and the words fly in from below. Behind them are the pages of rules (what every match starts with), the page
 *  with the other options and the credits. The star closes behind EXIT. VIDEO (FSD2VideoPage) and SAVE DATA (FSD2SavesPage) are the port's own.
 *  What was changed on a page is saved when it closes.
 *  What it looks like, says and leads to is data: FSD2OptionsLook in DA_SD2_FrontEnd.
 */
class PRJSD_API FSD2OptionsFlow
{
public:
	enum class EPhase : uint8 { Opens, Name, FlyIn, Menu, FlyOut, Page, Closes, Film, Finished };
	/** what is heard: the song of these screens, nothing (the film has its own), or the main menu's again */
	enum class ESong : uint8 { Own, None, Menus };

	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	FSD2BallMenu Menu;
	FSD2RulesScreen Page;
	FSD2VideoPage Video;
	FSD2SavesPage Saves;
	/** what saves the options and holds the games */
	USD2SaveSubsystem* Games = nullptr;
	FSD2MenuBackground Bg;
	FSD2MenuWorld World;
	FSD2MenuPad Pad;
	TArray<ESD2MenuSound> Sounds;

	void Begin(const FSD2MenuArt& InArt) { Begin(InArt, 0); }
	/** one menu frame; false: nothing was drawn, the picture stays */
	bool Tick(uint16 Held, FSD2MenuCanvas& C);
	/** the film is over: everything begins anew, with the cursor where it was */
	void EndFilm() { Begin(*Art, Menu.Cursor); }
	/** the main menu can come */
	bool IsFinished() const { return Phase == EPhase::Finished && Wait == 0; }
	ESong GetSong() const { return Phase == EPhase::Film ? ESong::None : Phase == EPhase::Finished ? ESong::Menus : ESong::Own; }
	/** the page that is open, or was the last one */
	const FSD2RulesScreen& GetPage() const;
	/** the words of the column, from above */
	const TArray<const FSD2OptionsEntry*>& GetEntries() const { return Entries; }
	FString DebugState() const;

private:
	const FSD2MenuArt* Art = nullptr;
	const FSD2OptionsLook* Look = nullptr;
	/** the look of its pages of rules */
	FSD2RulesLook Rules;
	TArray<const FSD2OptionsEntry*> Entries;
	/** the word that was chosen; none while the column is there */
	const FSD2OptionsEntry* Opened = nullptr;
	TSharedPtr<FSD2MenuHeaderObj> Name;
	/** for so many frames nothing is drawn: the console loads */
	int32 Wait = 0;

	FSD2RulesScreen& EditPage() { return const_cast<FSD2RulesScreen&>(GetPage()); }
	void Begin(const FSD2MenuArt& InArt, int32 Cursor);
	void Go(EPhase Next) { Phase = Next; PhaseFrame = 0; }
	void MoveStar(bool bCloses);
	void ShowMenu();
	void OpenPage();
	void Input();
	/** the star has closed: behind it comes the film or the end */
	void OnClosed();
	void Frame(uint16 Held);
};

/** The widget of OPTIONS: runs its screens (GameFrame, 60 Hz), draws them, and plays the film of the credits over them. */
UCLASS()
class PRJSD_API USD2OptionsWidget : public USD2MenuScreenWidget
{
	GENERATED_BODY()

public:

	void Begin();
	/** one menu frame; the screens listen to pad 1, START of every pad ends the film */
	void GameFrame(TConstArrayView<uint16> Pads);
	const FSD2OptionsFlow& GetFlow() const { return Flow; }
	FSD2MenuBackground& GetBackground() { return Flow.Bg; }
	/** the song that belongs to what is there now; none: silence */
	USoundBase* GetSong() const;
	FString GetDebugState() const;

private:

	FSD2OptionsFlow Flow;

	UPROPERTY(Transient)
	TObjectPtr<USD2MovieWidget> Film;

	/** what the film needs, loaded while the words are looked at: so its sound begins with its first picture */
	TSharedPtr<FStreamableHandle> FilmParts;

	uint16 PadsBefore[SD2::NumPads] = {};
	/** how many frames have drawn something, for tests */
	int32 Drawn = 0;

	void ShowFilm();
	void HideFilm();
};
