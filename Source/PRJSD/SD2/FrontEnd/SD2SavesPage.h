// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/FrontEnd/SD2RulesScreen.h"

class USD2SaveSubsystem;

/**
 *  SAVE DATA, a page SmackDown! 2 doesn't have: the games that are saved, each with the date of its season (USD2SaveSubsystem). It works like the
 *  pages of rules: the pop-up of a place says what can be done with it, save, load or delete. The game that is saved by itself is the one that is
 *  played, so there is nothing to be done with it. OPTIONS and the season's first menu lead here.
 */
class PRJSD_API FSD2SavesPage : public FSD2RulesScreen
{
public:
	enum class EAction : uint8 { Save, Load, Delete };

	void Begin(const FSD2MenuArt& InArt, const FSD2SavesLook& InLook, USD2SaveSubsystem& InSaves);
	virtual bool Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C) override;

	/** the place a row stands for, INDEX_NONE: none (EXIT) */
	int32 SlotOf(int32 Row) const;
	/** what can be done with it, from above */
	TArray<EAction> ActionsOf(int32 Slot) const;
	/** what a row says on its right side */
	FString NameOf(int32 Row) const { return Said.IsValidIndex(Row) ? Said[Row] : FString(); }
	const FSD2MenuBox& GetBox() const { return Box; }
	virtual FString DebugState() const override;

protected:
	virtual void NameValues(FRow& Row) override;
	virtual bool IsFixed(int32 Row) const override { return SlotOf(Row) == 0; }
	virtual FString GetValueName(const FRow& Row) const override { return NameOf(int32(&Row - Rows.GetData())); }
	virtual void Changed(const FRow& Row) override;

private:
	/** Asks: whether it is to be done. Works: until it has been. Says: that it has, or has not */
	enum class EState : uint8 { None, Asks, Works, Says };

	const FSD2SavesLook* Saves = nullptr;
	USD2SaveSubsystem* Games = nullptr;
	/** the page of the data, with a row for each place */
	FSD2RulesPage Mine;
	/** what the rows say, and what it was made from */
	TArray<FString> Said;
	int32 Revision = INDEX_NONE;

	EState State = EState::None;
	EAction Action = EAction::Save;
	int32 Slot = INDEX_NONE;
	/** whether it has worked; it is known a little later, and nobody may be here any more then */
	TSharedPtr<TOptional<bool>> Worked;
	FSD2MenuBox Box;

	void Refresh();
	void Do();
	void Say();
	void DrawDetails(FSD2MenuCanvas& C) const;
};
