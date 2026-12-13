bool IsCompactLength(EMode Mode, int32 RequestedPathLength)
{
    return Mode == EMode::HeroineRescue ? RequestedPathLength == 11 || RequestedPathLength == 12
        : RequestedPathLength >= 9 && RequestedPathLength <= 12;
}
