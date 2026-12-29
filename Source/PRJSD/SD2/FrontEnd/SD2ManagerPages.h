// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2TeamScreens.h"

/** MANAGERS (0x800c3268, 0x800c34e8): who has whom, and what can be done with them. */
class PRJSD_API FSD2ManagersPage : public FSD2TeamMenuPage
{
public:
	explicit FSD2ManagersPage(FSD2TeamsContext& InCtx);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;
	virtual void MarkWords() override;

private:
	FSD2TeamList List;
};

/** NEW and EDIT (0x800c3aa4, 0x800c5e9c): the two of a pair, and DECISION. */
class PRJSD_API FSD2PairPage : public FSD2TeamMenuPage
{
public:
	explicit FSD2PairPage(FSD2TeamsContext& InCtx);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Draw(FSD2MenuCanvas& C) override;
	virtual void MarkWords() override;

private:
	void Decide();
};

/** SELECT SUPERSTAR and SELECT MANAGER (0x800c4504, 0x800c4e34): whoever is ranked somewhere wrestles, the others can be managers. */
class PRJSD_API FSD2PairPersonPage : public FSD2TeamMenuPage
{
public:
	FSD2PairPersonPage(FSD2TeamsContext& InCtx, bool bInManager);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;

private:
	bool bManager;
	TArray<const USD2WrestlerData*> People;
	FSD2TeamChoice List;
	/** who it was when the page came */
	TSoftObjectPtr<USD2WrestlerData> Before;
	/** SD2's own mistake: whom the pair gets after a refusal, although another one is still seen (RE/original_bugs.md P18) */
	TOptional<TSoftObjectPtr<USD2WrestlerData>> Mistaken;

	TSoftObjectPtr<USD2WrestlerData>& Mine() const { return bManager ? Ctx.GetPair().Manager : Ctx.GetPair().Wrestler; }
	/** he has a manager already, or manages somebody else */
	bool IsTaken(const USD2WrestlerData* Man) const { return Ctx.IsInAnotherPair(Man, bManager); }
};

/** SELECT EDIT (0x800c5734, 0x800c59a4): which pair is changed? */
class PRJSD_API FSD2PairChoicePage : public FSD2TeamMenuPage
{
public:
	explicit FSD2PairChoicePage(FSD2TeamsContext& InCtx);

protected:
	virtual void Input(uint16 Edge, int32 Way) override;
	virtual void Update() override { List.Update(Ctx.World); }
	virtual void Draw(FSD2MenuCanvas& C) override;

private:
	FSD2TeamChoice List;
};
