// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2MovieWidget.generated.h"

class APlayerController;
class UAudioComponent;
class UImage;
class USizeBox;
struct FSD2OptionsLook;

/** A film over the whole window with its sound: as big as fits, the rest is black. */
UCLASS()
class PRJSD_API USD2MovieWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** the film with the credits over everything else that is there; null: there is none */
	static USD2MovieWidget* ShowCredits(APlayerController* Owner, const FSD2OptionsLook& Look);
	/** it is over, or somebody has ended it */
	void Close();

	/** from its first picture on, Player draws it into Texture. False: it can't be opened */
	bool Play(const FSD2MovieFile& Movie, UBinkMediaPlayer* InPlayer, UBinkMediaTexture* InTexture);
	/** picture and sound are gone at once */
	void Stop();
	/** until its last picture, or until it was stopped */
	bool IsPlaying() const { return bPlaying; }
	FString GetDebugState() const;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

private:

	UPROPERTY(Transient)
	TObjectPtr<UBinkMediaPlayer> Player;

	UPROPERTY(Transient)
	TObjectPtr<UBinkMediaTexture> Texture;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Picture;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Sound;

	FSD2MovieFile Film;
	bool bPlaying = false;
	/** its first picture is there: the sound has begun */
	bool bBegun = false;
	/** seconds since it was opened, and since it has begun (at the moment Began) */
	float Waited = 0.0f;
	double Clock = 0.0;
	double Began = 0.0;
};
