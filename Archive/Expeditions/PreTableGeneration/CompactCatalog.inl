bool IsSupportedCompactRuntimeCatalog(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionSpec& Spec)
{
    const FSoftObjectPath Path(&Catalog);
    return (IsSupportedReconnaissanceSpec(Spec) && Path == FSoftObjectPath(ReconnaissanceEncounterRebalanceCatalogPath))
        || (IsSupportedLioraSpec(Spec) && Path == FSoftObjectPath(LioraEncounterRebalancePacingCatalogPath));
}
