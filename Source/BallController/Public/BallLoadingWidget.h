// Author: Claude
// 画面の右下に出す「Loading...」の表示。見た目を変えるときは、これを親にしたウィジェット BP を作り、
// クラスのデフォルトで値を変えて、タイトルと本編の GameMode の「Loading Widget Class」に指定する。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BallLoadingWidget.generated.h"

UCLASS()
class BALLCONTROLLER_API UBallLoadingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loading")
	FText LoadingText = FText::FromString(TEXT("Loading..."));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loading")
	FLinearColor TextColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loading", meta=(ClampMin="1"))
	int32 FontSize = 28;

	// 画面の右端・下端からの余白
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loading")
	FVector2D Margin = FVector2D(48.f, 32.f);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
