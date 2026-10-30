#include "QuadraAgentMeshes.h"
#include "QuadraMeshBuilder.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Math/RandomStream.h"
#include "TextureResource.h"

namespace
{
	constexpr double AgentCm = 100.0;

	const FLinearColor PaintOne(1.f, 1.f, 1.f, 1.f);
	const FLinearColor PaintTwo(1.f, 1.f, 1.f, 0.5f);
	const FLinearColor Tire(0.025f, 0.025f, 0.028f, 0.f);
	const FLinearColor TrimColor(0.04f, 0.04f, 0.045f, 0.f);
	const FLinearColor Chrome(0.45f, 0.46f, 0.48f, 0.f);
	const FLinearColor Glass(0.04f, 0.06f, 0.09f, 0.f);
	const FLinearColor HeadLamp(1.f, 0.95f, 0.85f, 0.f);
	const FLinearColor TailLamp(0.55f, 0.02f, 0.02f, 0.f);
	const FLinearColor Shoe(0.05f, 0.04f, 0.035f, 0.f);

	/** Caixa em metros, alinhada, pelo canto de baixo do centro (X, Y no meio; Z na base). */
	void Box(FQuadraMeshBuilder& Out, double X, double Y, double Z0, double SX, double SY, double SZ, const FLinearColor& Color, float Flag = 0.f)
	{
		Out.SetFlag(Flag);
		Out.AddBox(FVector(X, Y, Z0 + SZ * 0.5) * AgentCm, FVector(SX, SY, SZ) * AgentCm, 0, Color);
		Out.SetFlag(0.f);
	}

	/** Roda de eixo Y girada Turn voltas, com uma barra clara no cubo para o giro aparecer. */
	void Wheel(FQuadraMeshBuilder& Out, double X, double Y, double Radius, double Width, double Turn)
	{
		const double Angle = Turn * UE_TWO_PI;
		const FVector Center = FVector(X, Y, Radius) * AgentCm;
		Out.AddCylinder(Center, FVector::RightVector, Radius * AgentCm, Width * AgentCm, 10, Angle, Tire);
		const FQuat Spin(FVector::RightVector, Angle);
		Out.AddOrientedBox(Center, FVector(Radius * 1.3, Width + 0.02, Radius * 0.22) * AgentCm, Spin, Center, Chrome);
	}

	void Lamps(FQuadraMeshBuilder& Out, double FrontX, double BackX, double Spread, double Z, double Size)
	{
		for (const double Side : { -1.0, 1.0 })
		{
			Box(Out, FrontX, Side * Spread, Z, 0.05, Size * 1.6, Size, HeadLamp, 1.f);
			Box(Out, BackX, Side * Spread, Z, 0.05, Size * 1.4, Size, TailLamp, 2.f);
		}
	}

	void Car(const QuadraAgentMeshes::FVehicleSpec& S, FRandomStream& R, double Turn, FQuadraMeshBuilder& Out)
	{
		const int32 Body = R.RandRange(0, 3);
		const double L = S.LengthM * R.FRandRange(0.94f, 1.06f);
		const double W = S.WidthM * R.FRandRange(0.96f, 1.04f);
		const double H = S.HeightM * (Body == 2 ? 1.15 : 1.0) * R.FRandRange(0.95f, 1.05f);
		const double Rw = QuadraAgentMeshes::WheelRadiusM(S) * (Body == 2 ? 1.1 : 1.0);
		const double Clear = Rw * 0.55;
		const double LowerH = H * 0.4;
		Box(Out, 0.0, 0.0, Clear, L, W, LowerH, PaintOne);
		// Cabine: sedã no meio, hatch até a traseira, utilitário comprida e alta, picape só na frente.
		double From = -0.28, To = 0.18;
		if (Body == 1) { From = -0.47; To = 0.16; }
		if (Body == 2) { From = -0.47; To = 0.2; }
		if (Body == 3) { From = -0.08; To = 0.24; }
		const double CabinX = (From + To) * 0.5 * L, CabinL = (To - From) * L;
		const double CabinZ = Clear + LowerH, CabinH = H - CabinZ - 0.06;
		Box(Out, CabinX, 0.0, CabinZ, CabinL, W * 0.9, CabinH, Glass, 3.f);
		Box(Out, CabinX, 0.0, CabinZ + CabinH, CabinL + 0.04, W * 0.92, 0.06, PaintOne);
		Box(Out, CabinX, 0.0, CabinZ, CabinL * 0.12, W * 0.92, CabinH, PaintOne);
		if (Body == 3)
		{
			// Caçamba: três paredes baixas atrás da cabine.
			const double BedFrom = -0.5 * L, BedTo = From * L - 0.05;
			const double BedL = BedTo - BedFrom;
			Box(Out, BedFrom + BedL * 0.5, W * 0.46, CabinZ, BedL, 0.06, 0.38, PaintOne);
			Box(Out, BedFrom + BedL * 0.5, -W * 0.46, CabinZ, BedL, 0.06, 0.38, PaintOne);
			Box(Out, BedFrom + 0.03, 0.0, CabinZ, 0.06, W * 0.92, 0.38, PaintOne);
		}
		Box(Out, L * 0.5 + 0.02, 0.0, Clear + 0.05, 0.1, W * 0.98, 0.2, TrimColor);
		Box(Out, -L * 0.5 - 0.02, 0.0, Clear + 0.05, 0.1, W * 0.98, 0.2, TrimColor);
		Lamps(Out, L * 0.5 + 0.01, -L * 0.5 - 0.01, W * 0.33, Clear + LowerH * 0.55, 0.12);
		for (const double Side : { -1.0, 1.0 })
		{
			Wheel(Out, L * 0.5 - Rw * 1.4, Side * (W * 0.5 - 0.12), Rw, 0.24, Turn);
			Wheel(Out, -L * 0.5 + Rw * 1.4, Side * (W * 0.5 - 0.12), Rw, 0.24, Turn);
		}
	}

	void Moto(const QuadraAgentMeshes::FVehicleSpec& S, double Turn, FQuadraMeshBuilder& Out)
	{
		const double L = S.LengthM;
		const double Rw = QuadraAgentMeshes::WheelRadiusM(S);
		Wheel(Out, L * 0.5 - Rw, 0.0, Rw, 0.12, Turn);
		Wheel(Out, -L * 0.5 + Rw, 0.0, Rw, 0.12, Turn);
		Box(Out, 0.0, 0.0, Rw * 1.2, L * 0.6, 0.3, 0.32, PaintOne);
		Box(Out, -L * 0.1, 0.0, Rw * 1.2 + 0.32, L * 0.32, 0.26, 0.08, TrimColor);
		Box(Out, L * 0.32, 0.0, Rw * 1.6, 0.08, 0.7, 0.05, Chrome);
		// Piloto: jaqueta na cor 2, capacete na cor 1.
		const double Seat = Rw * 1.2 + 0.4;
		Box(Out, -L * 0.08, 0.0, Seat, 0.32, 0.4, 0.58, PaintTwo);
		Box(Out, -L * 0.04, 0.0, Seat + 0.58, 0.28, 0.26, 0.28, PaintOne);
		for (const double Side : { -1.0, 1.0 })
		{
			Box(Out, L * 0.06, Side * 0.15, Seat - 0.35, 0.4, 0.12, 0.35, TrimColor);
			Box(Out, L * 0.12, Side * 0.24, Seat + 0.3, 0.45, 0.09, 0.09, PaintTwo);
		}
		Box(Out, L * 0.5 - 0.05, 0.0, Rw * 1.9, 0.06, 0.16, 0.12, HeadLamp, 1.f);
		Box(Out, -L * 0.5 + 0.05, 0.0, Rw * 1.9, 0.06, 0.14, 0.08, TailLamp, 2.f);
	}

	void Truck(const QuadraAgentMeshes::FVehicleSpec& S, FRandomStream& R, double Turn, FQuadraMeshBuilder& Out)
	{
		const double L = S.LengthM, W = S.WidthM, H = S.HeightM;
		const double Rw = QuadraAgentMeshes::WheelRadiusM(S);
		const double Clear = Rw * 0.9;
		const double CabL = R.FRandRange(1.7f, 2.1f);
		const double CabX = L * 0.5 - CabL * 0.5;
		Box(Out, 0.0, 0.0, Clear * 0.6, L - 0.2, W * 0.8, 0.3, TrimColor);
		Box(Out, CabX, 0.0, Clear, CabL, W, H * 0.72 - Clear, PaintOne);
		Box(Out, L * 0.5 - 0.02, 0.0, Clear + (H * 0.72 - Clear) * 0.45, 0.06, W * 0.92, (H * 0.72 - Clear) * 0.45, Glass, 3.f);
		const double CargoL = L - CabL - 0.2;
		const bool bTank = R.FRand() < 0.3f;
		if (bTank)
		{
			Out.AddCylinder(FVector(-L * 0.5 + CargoL * 0.5, 0.0, Clear + 0.2 + W * 0.45) * AgentCm, FVector::ForwardVector, W * 0.45 * AgentCm, CargoL * AgentCm, 12, 0.0, PaintTwo);
		}
		else
		{
			Box(Out, -L * 0.5 + CargoL * 0.5, 0.0, Clear + 0.15, CargoL, W, H - Clear - 0.15, PaintTwo);
		}
		Lamps(Out, L * 0.5 + 0.01, -L * 0.5 - 0.01, W * 0.38, Clear + 0.3, 0.16);
		for (const double Side : { -1.0, 1.0 })
		{
			Wheel(Out, L * 0.5 - 1.0, Side * (W * 0.5 - 0.15), Rw, 0.3, Turn);
			Wheel(Out, -L * 0.5 + 1.0, Side * (W * 0.5 - 0.15), Rw, 0.3, Turn);
			Wheel(Out, -L * 0.5 + 1.0 + Rw * 2.1, Side * (W * 0.5 - 0.15), Rw, 0.3, Turn);
		}
	}

	void Bus(const QuadraAgentMeshes::FVehicleSpec& S, double Turn, FQuadraMeshBuilder& Out)
	{
		const double L = S.LengthM, W = S.WidthM, H = S.HeightM;
		const double Rw = QuadraAgentMeshes::WheelRadiusM(S);
		const double Clear = Rw * 0.6;
		Box(Out, 0.0, 0.0, Clear, L, W, H - Clear, PaintOne);
		// Faixa de janelas dos dois lados, para-brisa e letreiro aceso.
		Box(Out, -0.1, 0.0, Clear + 1.05, L - 0.9, W + 0.03, H - Clear - 1.45, Glass, 3.f);
		Box(Out, L * 0.5 + 0.01, 0.0, Clear + 0.75, 0.05, W * 0.94, H - Clear - 1.0, Glass, 3.f);
		Box(Out, L * 0.5 + 0.03, 0.0, H - 0.3, 0.04, W * 0.7, 0.2, HeadLamp, 1.f);
		Box(Out, 0.0, 0.0, H, L * 0.3, W * 0.7, 0.25, PaintTwo);
		Lamps(Out, L * 0.5 + 0.01, -L * 0.5 - 0.01, W * 0.38, Clear + 0.35, 0.16);
		for (const double Side : { -1.0, 1.0 })
		{
			Wheel(Out, L * 0.5 - 1.7, Side * (W * 0.5 - 0.18), Rw, 0.3, Turn);
			Wheel(Out, -L * 0.5 + 2.0, Side * (W * 0.5 - 0.18), Rw, 0.3, Turn);
		}
	}

	void HashOffsets(uint32& Hash, const TArray<FVector>& Offsets)
	{
		for (const FVector& V : Offsets)
		{
			for (const double C : { V.X, V.Y, V.Z })
			{
				const int64 Q = FMath::RoundToInt64(C * 10.0);
				for (int32 i = 0; i < 8; ++i)
				{
					Hash = (Hash ^ static_cast<uint8>(Q >> (i * 8))) * 16777619u;
				}
			}
		}
	}
}

bool QuadraAgentMeshes::ParseVehicleShape(const FString& Text, EVehicleShape& Out)
{
	if (Text == TEXT("carro")) { Out = EVehicleShape::Car; return true; }
	if (Text == TEXT("moto")) { Out = EVehicleShape::Moto; return true; }
	if (Text == TEXT("caminhao")) { Out = EVehicleShape::Truck; return true; }
	if (Text == TEXT("onibus")) { Out = EVehicleShape::Bus; return true; }
	return false;
}

double QuadraAgentMeshes::WheelRadiusM(const FVehicleSpec& Spec)
{
	switch (Spec.Shape)
	{
	case EVehicleShape::Moto: return 0.3;
	case EVehicleShape::Truck: return 0.48;
	case EVehicleShape::Bus: return 0.5;
	default: return 0.31 * FMath::Clamp(Spec.HeightM / 1.5, 0.8, 1.3);
	}
}

void QuadraAgentMeshes::BuildVehicle(const FVehicleSpec& Spec, uint32 Seed, double Turn, FQuadraMeshBuilder& Out)
{
	FRandomStream Random(static_cast<int32>(Seed & 0x7fffffff));
	switch (Spec.Shape)
	{
	case EVehicleShape::Moto: Moto(Spec, Turn, Out); break;
	case EVehicleShape::Truck: Truck(Spec, Random, Turn, Out); break;
	case EVehicleShape::Bus: Bus(Spec, Turn, Out); break;
	default: Car(Spec, Random, Turn, Out); break;
	}
}

void QuadraAgentMeshes::BuildPedestrian(uint32 Seed, double Phase, const FLinearColor& Skin, FQuadraMeshBuilder& Out)
{
	FRandomStream Random(static_cast<int32>(Seed & 0x7fffffff));
	const double Scale = Random.FRandRange(0.92f, 1.08f);
	const double Shoulders = Random.FRandRange(0.34f, 0.42f);
	const bool bLongHair = Random.FRand() < 0.4f;
	const bool bSkirt = Random.FRand() < 0.25f;
	const FLinearColor Hair = Random.FRand() < 0.5f ? FLinearColor(0.03f, 0.02f, 0.015f, 0.f) : FLinearColor(0.12f, 0.06f, 0.03f, 0.f);
	const FLinearColor SkinColor(Skin.R, Skin.G, Skin.B, 0.f);

	const double Swing = FMath::Sin(Phase * UE_TWO_PI);
	// Dois passos por ciclo: o corpo sobe um pouco a cada passo.
	const double Bob = 0.025 * (1.0 - FMath::Cos(Phase * 2.0 * UE_TWO_PI)) * 0.5;
	const double Hip = 0.88;
	auto M = [Scale](double X, double Y, double Z) { return FVector(X, Y, Z) * Scale * AgentCm; };

	for (const double Side : { -1.0, 1.0 })
	{
		const FQuat LegSwing(FVector::RightVector, FMath::DegreesToRadians(28.0) * Swing * Side);
		const FVector Pivot = M(0.0, Side * 0.09, Hip + Bob);
		Out.AddOrientedBox(M(0.0, Side * 0.09, Hip + Bob - 0.43), FVector(0.14, 0.13, 0.86) * Scale * AgentCm, LegSwing, Pivot, bSkirt ? SkinColor : PaintTwo);
		Out.AddOrientedBox(M(0.05, Side * 0.09, Hip + Bob - 0.84), FVector(0.26, 0.12, 0.08) * Scale * AgentCm, LegSwing, Pivot, Shoe);
		const FQuat ArmSwing(FVector::RightVector, -FMath::DegreesToRadians(22.0) * Swing * Side);
		const FVector Shoulder = M(0.0, Side * (Shoulders * 0.5 + 0.05), 1.4 + Bob);
		Out.AddOrientedBox(M(0.0, Side * (Shoulders * 0.5 + 0.05), 1.4 + Bob - 0.28), FVector(0.1, 0.09, 0.56) * Scale * AgentCm, ArmSwing, Shoulder, PaintOne);
		Out.AddOrientedBox(M(0.0, Side * (Shoulders * 0.5 + 0.05), 1.4 + Bob - 0.62), FVector(0.08, 0.08, 0.12) * Scale * AgentCm, ArmSwing, Shoulder, SkinColor);
	}
	if (bSkirt)
	{
		Out.AddBox(M(0.0, 0.0, Hip + Bob - 0.18), FVector(0.3, Shoulders * 0.95, 0.42) * Scale * AgentCm, 0, PaintTwo);
	}
	Out.AddBox(M(0.0, 0.0, Hip + Bob + 0.27), FVector(0.24, Shoulders, 0.58) * Scale * AgentCm, 0, PaintOne);
	Out.AddBox(M(0.0, 0.0, 1.58 + Bob), FVector(0.2, 0.18, 0.24) * Scale * AgentCm, 0, SkinColor);
	Out.AddBox(M(-0.02, 0.0, 1.71 + Bob), FVector(0.22, 0.2, 0.05) * Scale * AgentCm, 0, Hair);
	if (bLongHair)
	{
		Out.AddBox(M(-0.1, 0.0, 1.5 + Bob), FVector(0.05, 0.2, 0.3) * Scale * AgentCm, 0, Hair);
	}
}

bool QuadraAgentMeshes::BakeOffsets(int32 Frames, TFunctionRef<void(double Phase, FQuadraMeshBuilder&)> Pose, TArray<FVector>& OutOffsets, int32& OutCorners, uint32& OutHash)
{
	FQuadraMeshBuilder Rest;
	Pose(0.0, Rest);
	TArray<FVector> RestCorners;
	Rest.GetCorners(RestCorners);
	OutCorners = RestCorners.Num();
	OutOffsets.Reset(OutCorners * Frames);
	OutHash = Rest.Hash();
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		FQuadraMeshBuilder Posed;
		Pose(Frame / double(Frames), Posed);
		TArray<FVector> Corners;
		Posed.GetCorners(Corners);
		if (Corners.Num() != OutCorners)
		{
			// A pose mudou a topologia: a textura não teria como casar as colunas.
			return false;
		}
		for (int32 i = 0; i < OutCorners; ++i)
		{
			OutOffsets.Add(Corners[i] - RestCorners[i]);
		}
	}
	HashOffsets(OutHash, OutOffsets);
	return true;
}

QuadraAgentMeshes::FAnimatedMesh QuadraAgentMeshes::BuildAnimated(UObject* Outer, FName Name, int32 Frames, TFunctionRef<void(double Phase, FQuadraMeshBuilder&)> Pose)
{
	FAnimatedMesh Result;
	TArray<FVector> Offsets;
	int32 Corners = 0;
	if (!BakeOffsets(Frames, Pose, Offsets, Corners, Result.Hash) || Corners == 0)
	{
		return Result;
	}
	FQuadraMeshBuilder Rest;
	Rest.SetUseVertexIds(true);
	Pose(0.0, Rest);
	Result.Mesh = Rest.Build(Outer, Name, 1);
	Result.Frames = Frames;

	// Uma coluna por canto, uma linha por quadro; o deslocamento em cm, em meia precisão.
	UTexture2D* Texture = UTexture2D::CreateTransient(Corners, Frames, PF_FloatRGBA, FName(*(Name.ToString() + TEXT("_VAT"))));
	if (!Texture)
	{
		return Result;
	}
	Texture->Filter = TF_Nearest;
	Texture->SRGB = false;
	Texture->AddressX = TA_Clamp;
	Texture->AddressY = TA_Clamp;
	Texture->NeverStream = true;
	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	FFloat16Color* Texels = static_cast<FFloat16Color*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 i = 0; i < Offsets.Num(); ++i)
	{
		Texels[i] = FFloat16Color(FLinearColor(Offsets[i].X, Offsets[i].Y, Offsets[i].Z, 1.f));
	}
	Mip.BulkData.Unlock();
	Texture->UpdateResource();
	Result.Vat = Texture;
	return Result;
}
