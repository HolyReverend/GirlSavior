#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorVisualNovelCatalog.generated.h"

class UDataTable;
class UTexture2D;
class UGirlSaviorVisualNovelWidget;
struct FGirlSaviorDialogueSceneRow;

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorVisualNovelCatalog : public UDataAsset
{
    GENERATED_BODY()

public:
    // Реестр сцен. Задаёт режим показа и первую реплику каждой сцены.
    UPROPERTY(EditAnywhere, Category="Dialogue")
    TObjectPtr<UDataTable> Scenes;

    // Справочник говорящих. По его ключам панель находит имена персонажей.
    UPROPERTY(EditAnywhere, Category="Dialogue")
    TObjectPtr<UDataTable> Speakers;

    // Справочник выражений. Связывает персонажа и выражение с портретом.
    UPROPERTY(EditAnywhere, Category="Dialogue")
    TObjectPtr<UDataTable> Emotions;

    // Таблицы реплик и ответов по ID сцены из реестра.
    UPROPERTY(EditAnywhere, Category="Dialogue")
    TMap<FName, TObjectPtr<UDataTable>> LinesBySceneId;

    // Рисованный фон первого разговора у Костра.
    UPROPERTY(EditAnywhere, Category="Presentation")
    TObjectPtr<UTexture2D> CampfireBackground;

    // Фон диалогов у Стола экспедиций. Читатель показывает его за портретами.
    UPROPERTY(EditAnywhere, Category="Presentation")
    TObjectPtr<UTexture2D> ExpeditionTableBackground;

    // Названия сцен по ID для журнала, списка тем и подтверждения замены сохранённой точки.
    UPROPERTY(EditAnywhere, Category="Presentation")
    TMap<FName, FText> SceneTitles;

    // Панель чтения и управления диалогом. Без ссылки используется встроенная панель.
    UPROPERTY(EditAnywhere, Category="Presentation")
    TSubclassOf<UGirlSaviorVisualNovelWidget> ReaderWidgetClass;

    const FGirlSaviorDialogueSceneRow* FindBoundVisualNovelScene(FName SceneId, const UDataTable*& OutLines) const;
};
