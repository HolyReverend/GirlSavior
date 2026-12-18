// Cache only presentation. The gate and session still check the live admission state.
FText UGirlSaviorExpeditionTransitionSubsystem::BuildEntrancePrompt(
    const AGirlSaviorCampPlayerController& Controller, const FGirlSaviorDoorProjection& View, bool bCanDepart) const
{
    using GirlSavior::Passage::EMode;
    const auto* State = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>()->GetCommittedCampaignState();
    if (!State) return FText::GetEmpty();
    FText DoorSummary;
    if (bCanDepart)
    {
        TArray<FText> Names;
        const auto& Loadout = State->ConfirmedLoadout;
        for (FName Id : {Loadout.Slot1, Loadout.Slot2, Loadout.Slot3})
        {
            if (Id.IsNone()) continue;
            if (const auto* Row = Catalog->WeaponTable->FindRow<FGirlSaviorWeaponRow>(Id, TEXT("Entrance"), false))
                Names.Add(Row->DisplayName);
        }
        for (FName Id : State->ConfirmedSupportIds)
        {
            if (const auto* Heroine = Catalog->FindOffer(Id).Heroine) Names.Add(Heroine->DisplayName);
        }
        if ((View.Door.Mode == EMode::ResourceGathering || View.Door.Mode == EMode::Weapon) && State->bSearchForLioraRing
            && GirlSavior::Story::CanSearchForLioraCopperRing(*State)
            && !State->Visits.FindRequestReservation(GirlSavior::ExpeditionRequests::LioraCopperRingId, State->GetActiveExpeditionCheckpoint()).IsValid())
            Names.Add(LOCTEXT("Ring", "Кольцо Лиоры"));
        DoorSummary = FText::Join(LOCTEXT("Separator", " · "), Names);
    }
    FText Prompt;
    const auto& Id = SelectedDoor;
    FGirlSaviorExpeditionSpec Spec;
    FText Error;
    if (Catalog->ResolveExpedition(Id, Spec, Error))
    {
        const bool bReplay = View.Door.Mode == EGirlSaviorExpeditionResultRunType::ResourceReplay;
        const FText Name = bReplay || Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
            ? LOCTEXT("GatherPath", "Сбор ресурсов") : Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance
            ? LOCTEXT("ReconPath", "Разведка") : Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch
            ? LOCTEXT("WeaponPath", "Поиск оружия") : Spec.DisplayName;
        const FText Region = LOCTEXT("Abyss", "Бездна");
        if (bCanDepart)
        {
            FText Goal;
            switch (View.Door.Mode)
            {
            case EMode::Weapon:
                if (const auto* Item = Catalog->WeaponTable->FindRow<FGirlSaviorWeaponRow>(Spec.RewardWeaponId, TEXT("Door reward"), false))
                    Goal = FText::Format(LOCTEXT("FindAndDeliver", "Пройдите охрану и вынесите оружие · {0}"), Item->DisplayName);
                break;
            case EMode::ResourceReplay: Goal = LOCTEXT("ClearLocation", "Зачистите зал и заберите припасы"); break;
            case EMode::HeroineRescue: Goal = LOCTEXT("Evacuate", "Защитите портал до эвакуации"); break;
            case EMode::Hunt: Goal = LOCTEXT("HuntGoal", "Победите отмеченную цель · Деталь оружия"); break;
            case EMode::Reconnaissance: Goal = LOCTEXT("Survey", "Активируйте два ориентира"); break;
            case EMode::ResourceGathering: Goal = LOCTEXT("GatherGoal", "Материалы · Откройте два тайника"); break;
            default: break;
            }
            const FText Risk = View.Door.Mode == EMode::Hunt ? LOCTEXT("HuntDanger", "Опасность — цель охоты")
                : LOCTEXT("GuardDanger", "На пути враги");
            if (View.Availability == EGirlSaviorVisitAvailability::Suspended)
            {
                const auto& Objective = View.Objective;
                const FText Progress = Objective.TargetCount > 0
                    ? FText::Format(LOCTEXT("Counts", "{0}/{1}"), FText::AsNumber(Objective.CurrentCount),
                        FText::AsNumber(Objective.TargetCount)) : LOCTEXT("Held", "поход отложен");
                Prompt = FText::Format(LOCTEXT("ResumeAtAnchor",
                    "{0} · {1} · {2}\n{3} · {4}\n{5}\nВойдите, чтобы продолжить · [{6}] Отказаться · [{7}] Подготовка"),
                    Region, Name, Progress, Goal, Risk, DoorSummary, Controller.GetCampAbandonKeyText(),
                    Controller.GetCampPreparationKeyText());
            }
            else
            {
                Prompt = FText::Format(LOCTEXT("ReadyAtAnchor", "{0} · {1} · [{4}] Подготовка\n{2} · {5}\n{3}"),
                    Region, Name, Goal, DoorSummary, Controller.GetCampPreparationKeyText(), Risk);
            }
        }
        else
        {
            FText Reason = LOCTEXT("NotReady", "Проверьте подготовку у Стола");
            if (View.Availability == EGirlSaviorVisitAvailability::Completed) Reason = LOCTEXT("CompleteDoor", "Задание выполнено");
            else if (View.Availability == EGirlSaviorVisitAvailability::Unavailable) Reason = LOCTEXT("UnavailableDoor", "Проход временно недоступен");
            else if (View.Availability == EGirlSaviorVisitAvailability::Locked)
            {
                if (Id == TEXT("Hunt.Stonebreaker")) Reason = LOCTEXT("HuntLock", "Сначала спасите Лиору");
                else if (Id == TEXT("Reconnaissance.Borderland")) Reason = LOCTEXT("ReconLock", "Постройте Стол II");
            }
            else if (Id == TEXT("Hunt.Stonebreaker") && State && State->HuntTargetId.IsNone())
                Reason = FText::Format(LOCTEXT("HuntTarget", "[{0}] Выберите оружие для награды"), Controller.GetCampPreparationKeyText());
            Prompt = FText::Format(LOCTEXT("UnavailableAtAnchor", "{0} · {1}\n{2}"), Region, Name, Reason);
        }
    }
    return Prompt;
}
