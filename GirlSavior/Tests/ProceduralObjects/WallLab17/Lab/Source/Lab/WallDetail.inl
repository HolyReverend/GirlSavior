#pragma once

// Once per freshly generated side. Keep the four external edges intact, including on wedge stones.
inline void RefineWall(GirlSavior::AbyssWall::FMesh& Mesh)
{
    const int32 OriginalCount = Mesh.Positions.Num();
    check(OriginalCount % 4 == 0 && Mesh.Indices.Num() == OriginalCount / 4 * 6);
    for (int32 Base = 0; Base < OriginalCount; Base += 4)
    {
        const FLinearColor Mask = Mesh.Colors[Base];
        if (Mask.B < .4f || Mask.G > 0 || Mesh.Normals[Base].Y < .99999)
            continue;
        FVector Centre = FVector::ZeroVector;
        FVector2D CentreUV = FVector2D::ZeroVector;
        double ShortestCm = 1.e9;
        for (int32 I = 0; I < 4; ++I)
        {
            Centre += Mesh.Positions[Base + I] * .25;
            CentreUV += Mesh.UVs[Base + I] * .25;
            ShortestCm = FMath::Min(ShortestCm, FVector::Dist(Mesh.Positions[Base + I], Mesh.Positions[Base + (I+1)%4]));
        }
        if (ShortestCm < 30)
            continue;

        int32 Previous = Base;
        const int32 FirstAdded = Mesh.Positions.Num();
        const int32 FirstIndex = Mesh.Indices.Num();
        // Reuse the two old triangles for the innermost face.
        for (int32 Ring = 1; Ring <= 4; ++Ring)
        {
            const int32 Inner = Mesh.Positions.Num();
            const double T = Ring * .2;
            for (int32 I = 0; I < 4; ++I)
            {
                const int32 J = (I+1)%4;
                const double Blend = T + .04 * FMath::Sin(47. * Mask.R + 3.7*Ring + 5.2*I);
                FVector P = FMath::Lerp(Mesh.Positions[Base+I], Centre, Blend);
                const double Bed = FMath::Sin(.095*P.X + .176*P.Z + 81.*Mask.R);
                const double Flake = FMath::Cos(.19*P.X - .08*P.Z + 117.*Mask.R);
                P.Y += (.52*Bed + .35*Flake - .16) * FMath::Min(1., ShortestCm / 55.);
                P.Y = FMath::Min(P.Y, 40.0);
                Mesh.Positions.Add(P);
                Mesh.UVs.Add(FMath::Lerp(Mesh.UVs[Base+I], CentreUV, Blend));
                Mesh.Colors.Emplace(Mask.R, Mask.G, Mask.B, float(P.Z / 520.));
                Mesh.Normals.Add(FVector::ZeroVector);
                Mesh.Indices.Append({Previous+I, Previous+J, Inner+J, Previous+I, Inner+J, Inner+I});
            }
            Previous = Inner;
        }
        const int32 FaceIndex = Base / 4 * 6;
        for (int32 I = 0; I < 6; ++I)
            Mesh.Indices[FaceIndex+I] += Previous - Base;
        auto AccumulateNormal = [&Mesh, FirstAdded](int32 Index)
        {
            const int32* Corner = Mesh.Indices.GetData() + Index;
            const FVector Normal = FVector::CrossProduct(Mesh.Positions[Corner[2]] - Mesh.Positions[Corner[0]],
                Mesh.Positions[Corner[1]] - Mesh.Positions[Corner[0]]).GetSafeNormal();
            check(Normal.Y > 0);
            for (int32 I = 0; I < 3; ++I)
                if (Corner[I] >= FirstAdded)
                    Mesh.Normals[Corner[I]] += Normal;
        };
        AccumulateNormal(FaceIndex);
        AccumulateNormal(FaceIndex+3);
        for (int32 I = FirstIndex; I < Mesh.Indices.Num(); I += 3)
            AccumulateNormal(I);
        for (int32 I = FirstAdded; I < Mesh.Normals.Num(); ++I)
            Mesh.Normals[I].Normalize();
    }
}
