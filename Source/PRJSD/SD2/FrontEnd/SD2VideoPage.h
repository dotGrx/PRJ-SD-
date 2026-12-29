// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2VideoSettings.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/FrontEnd/SD2RulesScreen.h"

/**
 *  VIDEO, a page of the OPTIONS SmackDown! 2 doesn't have: the options of the picture (FSD2VideoOptions). It works like the other pages. DECISION
 *  uses the new options at once and saves them (USD2VideoSettings). If the window has changed it asks whether to keep that; without an answer
 *  the old one comes back by itself, so nobody is left with a picture they can't see.
 */
class PRJSD_API FSD2VideoPage : public FSD2RulesScreen
{
public:
	void Begin(const FSD2MenuArt& InArt, const FSD2VideoLook& InLook);
	virtual bool Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C) override;
	/** what the rows say */
	const FSD2VideoOptions& GetVideo() const { return Now; }
	const FSD2MenuBox& GetQuestion() const { return Box; }
	const FSD2VideoLook* GetVideoLook() const { return Video; }
	/** what a row says on its right side */
	FString NameOf(int32 Row) const { return GetValueName(Rows[Row]); }
	virtual FString DebugState() const override;

protected:
	virtual void NameValues(FRow& Row) override;
	virtual FString GetValueName(const FRow& Row) const override;
	virtual void Changed(const FRow& Row) override;
	virtual void Defaults() override;
	virtual bool Save() override;
	virtual bool IsFixed(int32 Row) const override;

private:
	const FSD2VideoLook* Video = nullptr;
	/** what the rows say, and what was in use before DECISION */
	FSD2VideoOptions Now, Old;
	/** the values of RESOLUTION */
	TArray<FIntPoint> Sizes;

	FSD2MenuBox Box;
	/** what it asks, with the seconds that are left */
	FSD2MenuMessage Question;
	int32 FramesLeft = 0;
	bool bTimeIsUp = false;

	/** the rows get the values of Now */
	void ShowNow();
	void NameSizes();
	void SaySeconds();
	/** the question is answered, or nobody has */
	void OnAnswered(FSD2MenuBackground& Bg);
};
