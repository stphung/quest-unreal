#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FinishSurvey.generated.h"

// Give the Python figure validator access to the same buffers as the live survey.
UCLASS()
class UFinishSurvey : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

  public:
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category = "Quest|Validation")
    static FString CheckFigure(const USkeletalMesh *Mesh, bool AllowPaint);
#endif
};
