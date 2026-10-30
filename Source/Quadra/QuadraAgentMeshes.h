#pragma once

#include "CoreMinimal.h"

class FQuadraMeshBuilder;
class UStaticMesh;
class UTexture2D;

/**
 * Veículos e pedestres paramétricos (M11), montados por código, e a animação
 * por textura de vértices (VAT): a mesma malha montada em várias poses (roda
 * girada, passo da caminhada) vira uma textura com o quanto cada canto anda em
 * cada quadro, e o material M_Animado move os cantos lendo essa textura.
 * Nenhum esqueleto: cada agente é só uma instância com a fase dele.
 *
 * Cor dos cantos: alfa 1 pinta com a cor 1 da instância (lataria, camisa),
 * alfa 0,5 com a cor 2 (carga, calça), alfa 0 fica com a cor escrita.
 */
namespace QuadraAgentMeshes
{
	enum class EVehicleShape : uint8
	{
		Car,
		Moto,
		Truck,
		Bus
	};

	bool ParseVehicleShape(const FString& Text, EVehicleShape& Out);

	struct FVehicleSpec
	{
		EVehicleShape Shape = EVehicleShape::Car;
		double LengthM = 4.3;
		double WidthM = 1.8;
		double HeightM = 1.5;
	};

	double WheelRadiusM(const FVehicleSpec& Spec);

	/** O veículo com as rodas giradas Turn voltas (0 a 1). Unidades da Unreal, chão em Z = 0, frente em +X. */
	void BuildVehicle(const FVehicleSpec& Spec, uint32 Seed, double Turn, FQuadraMeshBuilder& Out);

	/** Um pedestre na fase Phase do passo (0 a 1, dois passos por ciclo). Chão em Z = 0, frente em +X. */
	void BuildPedestrian(uint32 Seed, double Phase, const FLinearColor& Skin, FQuadraMeshBuilder& Out);

	struct FAnimatedMesh
	{
		UStaticMesh* Mesh = nullptr;
		UTexture2D* Vat = nullptr;
		int32 Frames = 0;
		/** Hash da malha parada e de todos os quadros: mesma semente, mesmo hash. */
		uint32 Hash = 0;
	};

	/** Cantos andando em cada quadro em relação à pose da fase 0, para a textura (Frames linhas x cantos colunas). */
	bool BakeOffsets(int32 Frames, TFunctionRef<void(double Phase, FQuadraMeshBuilder&)> Pose, TArray<FVector>& OutOffsets, int32& OutCorners, uint32& OutHash);

	FAnimatedMesh BuildAnimated(UObject* Outer, FName Name, int32 Frames, TFunctionRef<void(double Phase, FQuadraMeshBuilder&)> Pose);
}
