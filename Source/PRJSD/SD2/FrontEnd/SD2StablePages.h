// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2NameEntry.h"
#include "SD2/FrontEnd/SD2TeamScreens.h"

class USD2TeamData;

/** STABLES (0x800b982c, 0x800b9ab4): one stable after the other, and what can be done with them. */
class PRJSD_API FSD2StablesPage : public FSD2TeamMenuPage
{
public:
	explicit FSD2StablesPage(FSD2TeamsContext& InCtx);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;
	virtual void MarkWords() override;

private:
	FSD2TeamList List;
};

/** SELECT EDIT and SUPERSTARS (0x800bd380, 0x800bf6a8): the same list, out of which one is taken. */
class PRJSD_API FSD2StableChoicePage : public FSD2TeamMenuPage
{
public:
	/** bReadyMade: one of those the game came with, for the first free place */
	FSD2StableChoicePage(FSD2TeamsContext& InCtx, bool bInReadyMade);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;

private:
	bool bReadyMade;
	FSD2TeamList List;

	const USD2TeamData* GetReadyMade(int32 Index) const;
	/** a free place has nobody, a ready-made one may wait for somebody */
	bool CanBeTaken(int32 Index) const;
	void Take();
};

/** NEW and EDIT (0x800ba0ec, 0x800bdba4): what a stable has, and DECISION. */
class PRJSD_API FSD2StablePage : public FSD2TeamMenuPage
{
public:
	explicit FSD2StablePage(FSD2TeamsContext& InCtx);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Draw(FSD2MenuCanvas& C) override;
	virtual void MarkWords() override;

private:
	const TArray<FSD2TeamWord>& MainWords() const { return Ctx.bNew ? Look().Menus.NewStable : Look().Menus.OldStable; }
	void Choose();
	/** 0x800ba3b0, 0x800bde5c: can it be so? */
	void Decide();
};

/** ENTER A NAME (0x800bad50, 0x800bae80). */
class PRJSD_API FSD2StableNamePage : public FSD2TeamPage
{
public:
	explicit FSD2StableNamePage(FSD2TeamsContext& InCtx);
	virtual void Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override { return NameEntry.DebugState(); }

private:
	FSD2NameEntry NameEntry;
};

/** SELECT MEMBERS (0x800bb008, 0x800bb518): a place for each of them, and everybody there is. */
class PRJSD_API FSD2StableMembersPage : public FSD2TeamMenuPage
{
public:
	explicit FSD2StableMembersPage(FSD2TeamsContext& InCtx);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;
	virtual void MarkWords() override;

private:
	TArray<const USD2WrestlerData*> People;
	FSD2TeamChoice List;
	/** by the places; null: nobody has it yet. The stable gets them without gaps */
	TArray<const USD2WrestlerData*> Members;
};

/** MOVIES and MOVES (0x800bbd50, 0x800bc868): how it comes out. */
class PRJSD_API FSD2StableEntrancePage : public FSD2TeamMenuPage
{
public:
	FSD2StableEntrancePage(FSD2TeamsContext& InCtx, bool bInMovies);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;

private:
	bool bMovies;
	/** what there is: its name, whether it is there from the start, and whether it can be had now (0x800c7798, 0x800c79e0) */
	struct FItem
	{
		int32 Index = 0;
		FString Name;
		bool bSpecial = false, bIsThere = true;
	};
	TArray<FItem> Items;
	FSD2TeamChoice List;
};

/** BREAK UP (0x800bea58, 0x800bef30): one of them goes, or all of them do. */
class PRJSD_API FSD2StableBreakUpPage : public FSD2TeamMenuPage
{
public:
	explicit FSD2StableBreakUpPage(FSD2TeamsContext& InCtx);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;

private:
	/** what the words are for: one or all, then who, then DECISION */
	enum class EStep : uint8 { How, Who, Sure } Step = EStep::How;
	FSD2TeamChoice List;
};
