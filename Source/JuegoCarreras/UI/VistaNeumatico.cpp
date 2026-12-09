#include "UI/VistaNeumatico.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// rueda "media" del pack: cubierta, llanta, buje, freno y tornillos (centro del conjunto en el pack)
	const TCHAR* RutasPiezas[] = {
		TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_6.Object_6"),
		TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_4.Object_4"),
		TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_5.Object_5"),
		TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_7.Object_7"),
		TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_8.Object_8") };
	const FVector CentroPackVista(-1.5f, 90.9f, 29.f);

	void SoloCanal1(FLightingChannels& C)
	{
		C.bChannel0 = false;
		C.bChannel1 = true;
		C.bChannel2 = false;
	}
}

AVistaNeumatico::AVistaNeumatico()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetActorEnableCollision(false);

	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	SetRootComponent(Raiz);
	Giro = CreateDefaultSubobject<USceneComponent>(TEXT("Giro"));
	Giro->SetupAttachment(Raiz);

	for (int32 i = 0; i < UE_ARRAY_COUNT(RutasPiezas); ++i)
	{
		ConstructorHelpers::FObjectFinder<UStaticMesh> Malla(RutasPiezas[i]);
		UStaticMeshComponent* P = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Pieza%d"), i));
		P->SetupAttachment(Giro);
		if (Malla.Succeeded())
		{
			P->SetStaticMesh(Malla.Object);
		}
		P->SetRelativeLocation(-CentroPackVista);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->SetCastShadow(false);
		SoloCanal1(P->LightingChannels);
		Piezas.Add(P);
	}
	Cubierta = Piezas[0];

	static const TCHAR* Nombres[5] = { TEXT("Blando"), TEXT("Medio"), TEXT("Duro"), TEXT("Intermedio"), TEXT("Lluvia") };
	for (int32 i = 0; i < 5; ++i)
	{
		ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(*FString::Printf(TEXT("/Game/JuegoCarreras/Neumaticos/MI_Neumatico_%s.MI_Neumatico_%s"), Nombres[i], Nombres[i]));
		Materiales.Add(Mat.Succeeded() ? Mat.Object : nullptr);
	}

	// luz principal arriba-delante y relleno frio por detras, solo para la rueda
	LuzClave = CreateDefaultSubobject<UPointLightComponent>(TEXT("LuzClave"));
	LuzClave->SetupAttachment(Raiz);
	LuzClave->SetRelativeLocation(FVector(140.f, 90.f, 110.f));
	LuzClave->SetIntensityUnits(ELightUnits::Candelas);
	LuzClave->SetIntensity(220.f);
	LuzClave->SetAttenuationRadius(600.f);
	LuzClave->SetCastShadows(false);
	SoloCanal1(LuzClave->LightingChannels);
	LuzRelleno = CreateDefaultSubobject<UPointLightComponent>(TEXT("LuzRelleno"));
	LuzRelleno->SetupAttachment(Raiz);
	LuzRelleno->SetRelativeLocation(FVector(-120.f, -110.f, 40.f));
	LuzRelleno->SetIntensityUnits(ELightUnits::Candelas);
	LuzRelleno->SetIntensity(90.f);
	LuzRelleno->SetLightColor(FLinearColor(0.6f, 0.75f, 1.f));
	LuzRelleno->SetAttenuationRadius(600.f);
	LuzRelleno->SetCastShadows(false);
	SoloCanal1(LuzRelleno->LightingChannels);

	// camara a tres cuartos, un poco por encima
	Captura = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Captura"));
	Captura->SetupAttachment(Raiz);
	const FVector PosCam(150.f, 95.f, 45.f);
	Captura->SetRelativeLocation(PosCam);
	Captura->SetRelativeRotation((-PosCam).Rotation());
	Captura->FOVAngle = 33.f;
	Captura->bCaptureEveryFrame = false;
	Captura->bCaptureOnMovement = false;
	Captura->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Captura->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Captura->ShowFlags.SetAtmosphere(false);
	Captura->ShowFlags.SetFog(false);
	Captura->ShowFlags.SetVolumetricFog(false);
	Captura->ShowFlags.SetCloud(false);
	Captura->ShowFlags.SetMotionBlur(false);
	Captura->ShowFlags.SetDynamicShadows(false);
	Captura->ShowFlags.SetEyeAdaptation(false);
	Captura->ShowFlags.SetLensFlares(false);
	Captura->ShowFlags.SetBloom(false);
	Captura->PostProcessBlendWeight = 1.f;
	Captura->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Captura->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Captura->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Captura->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Captura->PostProcessSettings.bOverride_AutoExposureBias = true;
	Captura->PostProcessSettings.AutoExposureBias = 0.f;
	Captura->PostProcessSettings.bOverride_VignetteIntensity = true;
	Captura->PostProcessSettings.VignetteIntensity = 0.f;
}

void AVistaNeumatico::BeginPlay()
{
	Super::BeginPlay();
	Textura = UKismetRenderingLibrary::CreateRenderTarget2D(this, 256, 256, RTF_RGBA8, FLinearColor(0.f, 0.f, 0.f, 1.f));
	Captura->TextureTarget = Textura;
	for (UStaticMeshComponent* P : Piezas)
	{
		Captura->ShowOnlyComponents.Add(P);
	}
	SetCompuesto(1);
}

void AVistaNeumatico::SetCompuesto(int32 Indice)
{
	Indice = FMath::Clamp(Indice, 0, 4);
	if (Indice == Compuesto)
	{
		return;
	}
	Compuesto = Indice;
	if (Materiales.IsValidIndex(Indice) && Materiales[Indice])
	{
		Cubierta->SetMaterial(0, Materiales[Indice]);
	}
}

void AVistaNeumatico::SetActiva(bool bNueva)
{
	if (bNueva == bActiva)
	{
		return;
	}
	bActiva = bNueva;
	SetActorTickEnabled(bActiva);
	if (bActiva)
	{
		Captura->CaptureScene();
	}
}

void AVistaNeumatico::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActiva)
	{
		return;
	}
	// da la vuelta despacio sobre el eje vertical (se ven el flanco con la franja y la banda de rodadura)
	Angulo = FMath::Fmod(Angulo + 32.f * DeltaSeconds, 360.f);
	Giro->SetRelativeRotation(FRotator(0.f, Angulo, 0.f));
	Captura->CaptureScene();
}
