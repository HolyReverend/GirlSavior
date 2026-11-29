#include "Save/GirlSaviorCampaignSaveGame.h"

#include "Serialization/Archive.h"

void UGirlSaviorCampaignSaveGame::Serialize(FArchive& Ar)
{
    const uint32 PreviousPortFlags = Ar.GetPortFlags();
    FArchiveState& InnerState = Ar.GetInnermostState();
    const uint32 PreviousInnerPortFlags = InnerState.GetPortFlags();
    if (Ar.IsSaving())
    {
        // Preserve keyless FText histories. The editor otherwise assigns a random key on each save.
        Ar.SetPortFlags(PreviousPortFlags | PPF_Duplicate);
        InnerState.SetPortFlags(PreviousInnerPortFlags | PPF_Duplicate);
    }
    Super::Serialize(Ar);
    InnerState.SetPortFlags(PreviousInnerPortFlags);
    Ar.SetPortFlags(PreviousPortFlags);
    bArchiveError = Ar.IsError();
}
