#pragma once

#include "CoreMinimal.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "CocheVariedad.generated.h"

/**
 * Vehiculos del pack "Vehicle Variety Pack Volume 2" (Fab), carpeta /Game/VehicleVarietyVol2.
 * Usan la malla, la animacion de ruedas y las ruedas Chaos del pack, pero con la camara,
 * controles, faros, checkpoints y ayudas de conduccion del juego.
 */
UCLASS(Abstract)
class JUEGOCARRERAS_API ACocheVariedad : public ACarreraVehiculo
{
	GENERATED_BODY()

protected:
	struct FConfigVariedad
	{
		const TCHAR* Malla = nullptr;          // SkeletalMesh
		const TCHAR* Anim = nullptr;           // AnimBlueprint (sin _C)
		const TCHAR* RuedaDelantera = nullptr; // Blueprint de rueda (sin _C)
		const TCHAR* RuedaTrasera = nullptr;
		float Masa = 1500.f;
		float Par = 550.f;
		float RPM = 5400.f;
		EVehicleDifferential Traccion = EVehicleDifferential::RearWheelDrive;
		FVector CentroMasa = FVector::ZeroVector;
		bool bCentroMasa = false;
		float DistanciaCamara = 650.f;
		float AlturaCamara = 0.f;
		FVector Faro = FVector(220.f, 65.f, 70.f);  // Y = separacion lateral
		float FrenoMaximo = 4000.f;
		float RadioRueda = 0.f;                   // 0 = el de la clase de rueda
	};

	void Configurar(const FConfigVariedad& C);

	virtual void BeginPlay() override;

	/** Agarre comun para que todos se conduzcan parecido (las ruedas del pack traen 2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conduccion")
	float AgarreRuedas = 3.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conduccion")
	float GiroMaximoRuedas = 36.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conduccion")
	float FrenoRuedas = 4000.f;

	/** Radio de las ruedas (cm). 0 = el de la clase de rueda. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conduccion")
	float RadioRueda = 0.f;
};

/** Sedan familiar, traccion delantera: el mas facil de llevar. */
UCLASS()
class JUEGOCARRERAS_API ACocheSedan : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheSedan();
};

/** SUV 4x4: pesado pero con mucho agarre. */
UCLASS()
class JUEGOCARRERAS_API ACocheSUV : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheSUV();
};

/** Autocaravana: lenta y alta, cuidado en las curvas. */
UCLASS()
class JUEGOCARRERAS_API ACocheCamper : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheCamper();
};

/** Camion de caja: mucha masa, mucho par. */
UCLASS()
class JUEGOCARRERAS_API ACocheCamion : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheCamion();
};

// ---------- Vehicle Variety Pack (volumen 1): mallas del vol. 1 con ruedas y animacion Chaos ----------

/** Hatchback compacto, traccion delantera. */
UCLASS()
class JUEGOCARRERAS_API ACocheHatchback : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheHatchback();
};

/** Pickup, traccion trasera. */
UCLASS()
class JUEGOCARRERAS_API ACochePickup : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACochePickup();
};

/** Deportivo del pack, traccion trasera, el mas rapido del pack. */
UCLASS()
class JUEGOCARRERAS_API ACocheDeportivoGT : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheDeportivoGT();
};

/** SUV clasico 4x4. */
UCLASS()
class JUEGOCARRERAS_API ACocheSUVClasico : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheSUVClasico();
};

/** Camion grande con caja. */
UCLASS()
class JUEGOCARRERAS_API ACocheCamionGrande : public ACocheVariedad
{
	GENERATED_BODY()
public:
	ACocheCamionGrande();
};
