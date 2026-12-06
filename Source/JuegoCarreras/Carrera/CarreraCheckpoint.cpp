#include "Carrera/CarreraCheckpoint.h"
#include "Carrera/CarreraGameMode.h"
#include "Vehiculos/CarreraVehiculo.h"

#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"

ACarreraCheckpoint::ACarreraCheckpoint()
{
	PrimaryActorTick.bCanEverTick = false;

	Zona = CreateDefaultSubobject<UBoxComponent>(TEXT("Zona"));
	Zona->SetBoxExtent(FVector(100.f, 800.f, 300.f));
	Zona->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Zona->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Zona->SetCollisionResponseToAllChannels(ECR_Ignore);
	Zona->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
	Zona->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	Zona->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Zona->SetGenerateOverlapEvents(true);
	Zona->ShapeColor = FColor::Yellow;
	RootComponent = Zona;

	Flecha = CreateDefaultSubobject<UArrowComponent>(TEXT("Flecha"));
	Flecha->SetupAttachment(Zona);
	Flecha->ArrowSize = 4.f;
	Flecha->ArrowColor = FColor::Green;
	Flecha->SetHiddenInGame(true);

	Zona->OnComponentBeginOverlap.AddDynamic(this, &ACarreraCheckpoint::AlEntrar);
}

FTransform ACarreraCheckpoint::GetTransformReaparicion() const
{
	return Flecha->GetComponentTransform();
}

void ACarreraCheckpoint::SetMedioAncho(float MedioAncho)
{
	Zona->SetBoxExtent(FVector(150.f, FMath::Max(100.f, MedioAncho), 300.f));
}

float ACarreraCheckpoint::GetMedioAncho() const
{
	return Zona->GetUnscaledBoxExtent().Y;
}

void ACarreraCheckpoint::AlEntrar(UPrimitiveComponent* Componente, AActor* Otro, UPrimitiveComponent* OtroComp,
	int32 IndiceCuerpo, bool bBarrido, const FHitResult& Hit)
{
	ACarreraVehiculo* Vehiculo = Cast<ACarreraVehiculo>(Otro);
	if (!Vehiculo)
	{
		return;
	}

	if (ACarreraGameMode* GM = GetWorld()->GetAuthGameMode<ACarreraGameMode>())
	{
		GM->CheckpointAlcanzado(Vehiculo, this);
	}
}
