#include "Save/GirlSaviorCampaignSaveGame.h"

#include "Serialization/Archive.h"

void UGirlSaviorCampaignSaveGame::Serialize(FArchive& Ar)
{
    Super::Serialize(Ar);
    bArchiveError = Ar.IsError();
}
