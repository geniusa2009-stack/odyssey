#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "OdysseyNomad.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyNomadSmoke,"Odyssey.Nomad.SourceG1",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyNomadSmoke::RunTest(const FString&)
{
    const double Started=FPlatformTime::Seconds();
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Started]()
    {
        for (const auto& C:GEngine->GetWorldContexts())
        {
            UWorld* World=C.World();
            if (!World || !World->IsGameWorld() || World->GetTimeSeconds()<1) continue;
            for (TActorIterator<AOdysseyNomad> It(World);It;++It)
            {
                auto* N=*It;
                TestEqual(TEXT("G1 assembly"),N->PieceCount(),44);
                TInlineComponentArray<UStaticMeshComponent*> Parts(N);
                int32 Count=0;
                for (const auto* Part:Parts)
                {
                    const UStaticMesh* Mesh=Part->GetStaticMesh();
                    if (!Mesh || !Mesh->GetPathName().StartsWith(TEXT("/Game/Vehicles/"))) continue;
                    ++Count;
                    TestEqual(Part->GetName(),Mesh->GetNumLODs(),4);
                    for (const auto& Slot:Mesh->GetStaticMaterials())
                        TestTrue(Part->GetName(),Slot.MaterialInterface!=nullptr);
                }
                TestEqual(TEXT("Resolved meshes"),Count,44);
                TestTrue(TEXT("G1 parked and sealed"),N->IsParkingBrakeOn() && N->HatchFraction()==0);
                AddInfo(TEXT("Nomad source smoke / 44 components / 4 LODs / assigned materials"));
                return true;
            }
        }
        if (FPlatformTime::Seconds()-Started<50) return false;
        AddError(TEXT("Earth Command did not spawn NOMAD"));
        return true;
    }));
    return true;
}
#endif
