#include "BuildingShape.h"
#include "Math/RandomStream.h"

namespace
{
	/** Altura de um andar, a mesma da grade de janelas do M_Predio. */
	constexpr double ShapeFloorM = 3.2;
	/** Beiral do telhado para fora da parede, de cada lado. */
	constexpr double ShapeEaveM = 0.3;

	/** Monta as peças de um prédio: cada função de estilo usa estes tijolos. */
	struct FShaper
	{
		const FShapeInput& In;
		TArray<FShapePiece>& Out;
		FRandomStream Random;
		double W, D, H;
		float RoleShade[static_cast<int32>(EShapeColor::Count)];
		/** Middle of each painted parking space, for the cars of Dress(). */
		TArray<FVector2D, TInlineAllocator<16>> ParkingSpaces;

		FShaper(const FShapeInput& InInput, TArray<FShapePiece>& InOut)
			: In(InInput), Out(InOut), Random(static_cast<int32>(InInput.Seed & 0x7fffffff))
			, W(FMath::Max(2.0, InInput.WidthM)), D(FMath::Max(2.0, InInput.DepthM)), H(FMath::Max(2.0, InInput.HeightM))
		{
			// One draw per colour the buildings had until 12.15: another one here would change every building of every save.
			constexpr int32 FirstNewColor = static_cast<int32>(EShapeColor::Leaf);
			for (int32 i = 0; i < FirstNewColor; ++i)
			{
				RoleShade[i] = Random.GetFraction();
			}
			FRandomStream Extra(static_cast<int32>((InInput.Seed ^ 0x3C91B27Eu) & 0x7fffffff));
			for (int32 i = FirstNewColor; i < static_cast<int32>(EShapeColor::Count); ++i)
			{
				RoleShade[i] = Extra.GetFraction();
			}
		}

		double Rand(double Min, double Max) { return Max <= Min ? Min : Min + (Max - Min) * Random.GetFraction(); }
		int32 RandInt(int32 Min, int32 Max) { return Max <= Min ? Min : Random.RandRange(Min, Max); }
		bool Chance(double P) { return Random.GetFraction() < P; }
		double Front() const { return -D * 0.5; }
		double Back() const { return D * 0.5; }

		FShapePiece& Add(EShapeKind Kind, EShapeColor Color, double X, double Y, double Z0, double SX, double SY, double SZ, const FRotator& Rotation = FRotator::ZeroRotator)
		{
			FShapePiece& P = Out.AddDefaulted_GetRef();
			P.Kind = Kind;
			P.Color = Color;
			P.Size = FVector(FMath::Max(0.05, SX), FMath::Max(0.05, SY), FMath::Max(0.05, SZ));
			P.Center = FVector(X, Y, Z0 + P.Size.Z * 0.5);
			P.Rotation = Rotation;
			P.Windows = Kind == EShapeKind::Body ? 1.f : 0.f;
			// Plantação e madeira variam peça a peça; o resto do papel tem um tom só no prédio.
			P.Shade = (Color == EShapeColor::Crop || Color == EShapeColor::Wood) ? Random.GetFraction() : RoleShade[static_cast<int32>(Color)];
			return P;
		}

		FShapePiece& Body(double X, double Y, double Z0, double SX, double SY, double SZ, float Windows = 1.f, EShapeColor Color = EShapeColor::Wall)
		{
			FShapePiece& P = Add(EShapeKind::Body, Color, X, Y, Z0, SX, SY, SZ);
			P.Windows = Windows;
			return P;
		}

		FShapePiece& Solid(EShapeColor Color, double X, double Y, double Z0, double SX, double SY, double SZ, const FRotator& Rotation = FRotator::ZeroRotator)
		{
			return Add(EShapeKind::Solid, Color, X, Y, Z0, SX, SY, SZ, Rotation);
		}

		/** Telhado de duas águas sobre um retângulo SX x SY, com beiral; a cumeeira no lado mais comprido se bAlongX. */
		void Gable(EShapeColor Color, double X, double Y, double Z0, double SX, double SY, double RoofH, bool bAlongX)
		{
			if (bAlongX)
			{
				Add(EShapeKind::Gable, Color, X, Y, Z0, SX + ShapeEaveM * 2.0, SY + ShapeEaveM * 2.0, RoofH);
			}
			else
			{
				Add(EShapeKind::Gable, Color, X, Y, Z0, SY + ShapeEaveM * 2.0, SX + ShapeEaveM * 2.0, RoofH, FRotator(0.0, 90.0, 0.0));
			}
		}

		/** Telhado em serra: dentes ao longo de Y, cada um subindo para o fundo. */
		void Sawtooth(EShapeColor Color, double X, double Y, double Z0, double SX, double SY, int32 Teeth, double ToothH)
		{
			const double Step = SY / Teeth;
			for (int32 i = 0; i < Teeth; ++i)
			{
				Add(EShapeKind::Shed, Color, X, Y - SY * 0.5 + Step * (i + 0.5), Z0, SX, Step, ToothH);
			}
		}

		void Cylinder(EShapeColor Color, double X, double Y, double Z0, double Diameter, double Height)
		{
			Add(EShapeKind::Cylinder, Color, X, Y, Z0, Diameter, Diameter, Height);
		}

		/** Cilindro deitado ao longo de X (tora, cano). */
		void LyingCylinder(EShapeColor Color, double X, double Y, double Z0, double Diameter, double Length)
		{
			FShapePiece& P = Add(EShapeKind::Cylinder, Color, X, Y, Z0, Diameter, Diameter, Length, FRotator(90.0, 0.0, 0.0));
			// Deitado, a altura da peça no mundo é o diâmetro.
			P.Center.Z = Z0 + Diameter * 0.5;
		}

		void Parapet(double X, double Y, double Z0, double SX, double SY, double Height = 0.9, double Thick = 0.25)
		{
			Solid(EShapeColor::Trim, X, Y - SY * 0.5 + Thick * 0.5, Z0, SX, Thick, Height);
			Solid(EShapeColor::Trim, X, Y + SY * 0.5 - Thick * 0.5, Z0, SX, Thick, Height);
			Solid(EShapeColor::Trim, X - SX * 0.5 + Thick * 0.5, Y, Z0, Thick, SY - Thick * 2.0, Height);
			Solid(EShapeColor::Trim, X + SX * 0.5 - Thick * 0.5, Y, Z0, Thick, SY - Thick * 2.0, Height);
		}

		/** Caixas de máquina espalhadas no telhado, dentro de uma margem. */
		void RoofUnits(double X, double Y, double Z0, double SX, double SY, int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				const double UX = Rand(0.8, 2.2), UY = Rand(0.8, 2.2);
				const double FreeX = FMath::Max(0.0, SX * 0.5 - UX * 0.5 - 0.6), FreeY = FMath::Max(0.0, SY * 0.5 - UY * 0.5 - 0.6);
				Solid(EShapeColor::Metal, X + Rand(-FreeX, FreeX), Y + Rand(-FreeY, FreeY), Z0, UX, UY, Rand(0.6, 1.4));
			}
		}

		/** Vagas pintadas num estacionamento: faixas finas ao longo de Y. */
		void ParkingLines(double X, double Y, double SX, double SY)
		{
			const int32 Lines = FMath::Clamp(FMath::FloorToInt32(SX / 2.6), 0, 12);
			for (int32 i = 0; i <= Lines && SY > 3.0; ++i)
			{
				Solid(EShapeColor::Trim, X - SX * 0.5 + (SX / FMath::Max(1, Lines)) * i, Y + SY * 0.15, 0.0, 0.12, SY * 0.45, 0.08);
				if (i > 0)
				{
					ParkingSpaces.Add(FVector2D(X - SX * 0.5 + (SX / FMath::Max(1, Lines)) * (i - 0.5), Y + SY * 0.15));
				}
			}
		}

		// ---------------------------------------------------------------- what surrounds the building (13.0)

		/** True when the rectangle is inside the lot and nothing stands on it (paving and paint do not count). */
		/** Floor plan of the pieces something cannot be put on, filled as the pieces come. */
		TArray<FBox2D> Taken;
		int32 TakenUpTo = 0;

		bool IsFree(double X, double Y, double SX, double SY, double Margin = 0.15)
		{
			const FBox2D Wanted(FVector2D(X - SX * 0.5, Y - SY * 0.5), FVector2D(X + SX * 0.5, Y + SY * 0.5));
			if (Wanted.Min.X < -W * 0.5 - 0.01 || Wanted.Max.X > W * 0.5 + 0.01 || Wanted.Min.Y < Front() - 0.01 || Wanted.Max.Y > Back() + 0.01)
			{
				return false;
			}
			constexpr double Paint = 0.12, OverHead = 2.4;
			for (; TakenUpTo < Out.Num(); ++TakenUpTo)
			{
				const FShapePiece& P = Out[TakenUpTo];
				if (P.Size.Z <= Paint || P.Bottom() > OverHead)
				{
					continue;
				}
				FVector Corners[8];
				P.GetCorners(Corners);
				FBox2D& Box = Taken.Add_GetRef(FBox2D(ForceInit));
				for (const FVector& C : Corners)
				{
					Box += FVector2D(C.X, C.Y);
				}
			}
			for (const FBox2D& Box : Taken)
			{
				if (Box.ExpandBy(Margin).Intersect(Wanted))
				{
					return false;
				}
			}
			return true;
		}

		bool ParkCar(double X, double Y, bool bAlongY)
		{
			constexpr double CarLength = 4.4, CarWidth = 1.85, CarHeight = 1.5;
			if (!IsFree(X, Y, bAlongY ? CarWidth : CarLength, bAlongY ? CarLength : CarWidth))
			{
				return false;
			}
			Add(EShapeKind::Car, EShapeColor::Accent, X, Y, 0.0, CarLength, CarWidth, CarHeight, FRotator(0.0, bAlongY ? (Chance(0.5) ? 90.0 : -90.0) : (Chance(0.5) ? 0.0 : 180.0), 0.0));
			return true;
		}

		void Shrubs(int32 Tries, double X0, double X1, double Y0, double Y1)
		{
			for (int32 i = 0; i < Tries; ++i)
			{
				const double Size = Rand(0.9, 1.6);
				const double X = Rand(X0 + Size * 0.5, X1 - Size * 0.5), Y = Rand(Y0 + Size * 0.5, Y1 - Size * 0.5);
				if (IsFree(X, Y, Size, Size, 0.05))
				{
					Add(EShapeKind::Shrub, EShapeColor::Leaf, X, Y, 0.0, Size, Size, Size * 0.9);
				}
			}
		}

		/** A strip (hedge, fence) along a side of the lot, in short stretches so that what is in the way only opens a gap. */
		void Strip(EShapeColor Color, bool bAlongY, double Fixed, double From, double To, double Height, double Thick)
		{
			constexpr double Stretch = 2.0;
			const int32 Count = FMath::Max(1, FMath::FloorToInt32((To - From) / Stretch));
			const double Step = (To - From) / Count;
			for (int32 i = 0; i < Count; ++i)
			{
				const double At = From + Step * (i + 0.5);
				const double X = bAlongY ? Fixed : At, Y = bAlongY ? At : Fixed;
				const double SX = bAlongY ? Thick : Step, SY = bAlongY ? Step : Thick;
				if (IsFree(X, Y, SX, SY, -0.02))
				{
					Solid(Color, X, Y, 0.0, SX, SY, Height);
				}
			}
		}

		/** Solar panels on the sunny side of the first gable roof. */
		void RoofPanels()
		{
			const int32 Roof = Out.IndexOfByPredicate([](const FShapePiece& P) { return P.Kind == EShapeKind::Gable; });
			if (Roof == INDEX_NONE)
			{
				return;
			}
			const FShapePiece R = Out[Roof];
			const double Half = R.Size.Y * 0.5;
			const double Angle = FMath::RadiansToDegrees(FMath::Atan2(R.Size.Z, Half));
			const double Slope = FMath::Sqrt(Half * Half + R.Size.Z * R.Size.Z);
			const double Side = Chance(0.5) ? 1.0 : -1.0;
			const double PanelX = FMath::Min(R.Size.X * 0.6, Rand(2.4, 5.0)), PanelY = Slope * 0.55;
			if (R.Size.X < 4.0 || PanelY < 1.2)
			{
				return;
			}
			const FVector Local(Rand(-0.5, 0.5) * (R.Size.X * 0.8 - PanelX), Side * Half * 0.5, 0.08);
			const FVector At = R.Center + FRotator(0.0, R.Rotation.Yaw, 0.0).RotateVector(Local);
			FShapePiece& P = Solid(EShapeColor::Glass, At.X, At.Y, 0.0, PanelX, PanelY, 0.08, FRotator(0.0, R.Rotation.Yaw, Side * Angle));
			P.Center.Z = At.Z;
		}

		/**
		 * Yards, parked cars, hedges and roof panels (13.0). It runs after the building and draws from its own
		 * stream: the building of each seed stays the one it was.
		 */
		void Dress(const FString& Style)
		{
			Random.Initialize(static_cast<int32>((In.Seed ^ 0x5A17C3D9u) & 0x7fffffff));
			for (const FVector2D& Space : ParkingSpaces)
			{
				if (Chance(0.55))
				{
					ParkCar(Space.X, Space.Y, true);
				}
			}
			const bool bHome = Style == TEXT("casa") || Style == TEXT("mansao") || Style == TEXT("cabana");
			const bool bBlock = Style == TEXT("predio") || Style == TEXT("conjunto") || Style == TEXT("torre") || Style == TEXT("escritorio") || Style == TEXT("arranha_ceu");
			const bool bWork = Style == TEXT("galpao") || Style == TEXT("fabrica");
			const bool bShops = Style == TEXT("loja");
			const bool bCivic = Style == TEXT("publico") || Style == TEXT("escola") || Style == TEXT("hospital") || Style == TEXT("faculdade") || Style == TEXT("prefeitura") || Style == TEXT("banco");
			if (bHome)
			{
				// Driveway beside the house, with the car on it more often than not.
				const double Left = Chance(0.5) ? -1.0 : 1.0;
				bool bDriveway = false;
				for (int32 Try = 0; Try < 6 && !bDriveway; ++Try)
				{
					const double X = (Try < 3 ? Left : -Left) * (W * 0.5 - 1.25);
					const double Y = Front() + 2.6 + (Try % 3) * 1.8;
					if (IsFree(X, Y, 2.1, 4.8))
					{
						bDriveway = true;
						const double End = Y + 2.5;
						Solid(EShapeColor::Pavement, X, (Front() + End) * 0.5, 0.0, 2.3, End - Front(), 0.05);
						if (Chance(0.7))
						{
							ParkCar(X, Y, true);
						}
					}
				}
				// Path from the gate to the door.
				double Door = Front();
				while (Door < Front() + 6.0 && IsFree(0.0, Door + 0.25, 0.9, 0.4, 0.0))
				{
					Door += 0.4;
				}
				if (Door > Front() + 0.6)
				{
					Solid(EShapeColor::Trim, 0.0, (Front() + Door) * 0.5, 0.0, 1.0, Door - Front(), 0.045);
				}
				const double Kind = Rand(0.0, 1.0);
				const EShapeColor Fence = Kind < 0.45 ? EShapeColor::Leaf : Kind < 0.75 ? EShapeColor::Wood : EShapeColor::Trim;
				if (Kind < 0.9)
				{
					const double Height = Fence == EShapeColor::Leaf ? Rand(0.9, 1.5) : Rand(1.0, 1.7), Thick = Fence == EShapeColor::Leaf ? 0.55 : 0.12;
					Strip(Fence, false, Back() - Thick * 0.5, -W * 0.5, W * 0.5, Height, Thick);
					for (const double Side : { -1.0, 1.0 })
					{
						Strip(Fence, true, Side * (W * 0.5 - Thick * 0.5), Front() + 3.0, Back() - Thick, Height, Thick);
					}
				}
				Shrubs(RandInt(4, 9), -W * 0.5, W * 0.5, Front(), Back());
				if (Style != TEXT("cabana") && Chance(0.28))
				{
					RoofPanels();
				}
			}
			else if (bBlock || bCivic)
			{
				Shrubs(RandInt(6, 14), -W * 0.5, W * 0.5, Front(), Front() + FMath::Min(4.0, D * 0.3));
				Shrubs(RandInt(4, 10), -W * 0.5, W * 0.5, Back() - 4.0, Back());
				if (Chance(0.6))
				{
					Strip(EShapeColor::Leaf, false, Back() - 0.3, -W * 0.5, W * 0.5, 1.1, 0.6);
				}
				for (double X = -W * 0.5 + 1.4; X < W * 0.5 - 1.2; X += 2.6)
				{
					if (Chance(0.6))
					{
						ParkCar(X, Back() - 3.2, true);
					}
				}
			}
			else if (bWork)
			{
				// Containers and pallets in the yard, a wire fence at the back.
				for (int32 i = 0; i < 6; ++i)
				{
					const bool bAlongY = Chance(0.5);
					const double SX = bAlongY ? 2.44 : 6.06, SY = bAlongY ? 6.06 : 2.44;
					const double X = Rand(-W * 0.5 + SX * 0.5, W * 0.5 - SX * 0.5), Y = Rand(Front() + SY * 0.5, Back() - SY * 0.5);
					if (IsFree(X, Y, SX, SY, 0.3))
					{
						FShapePiece& Box = Solid(EShapeColor::Accent, X, Y, 0.0, SX, SY, 2.59);
						Box.Shade = Random.GetFraction();
						if (Chance(0.3))
						{
							FShapePiece& Top = Solid(EShapeColor::Accent, X, Y, 2.59, SX, SY, 2.59);
							Top.Shade = Random.GetFraction();
						}
					}
				}
				for (int32 i = 0; i < 5; ++i)
				{
					const double X = Rand(-W * 0.5 + 0.7, W * 0.5 - 0.7), Y = Rand(Front() + 0.7, Back() - 0.7);
					if (IsFree(X, Y, 1.2, 1.0, 0.2))
					{
						Solid(EShapeColor::Wood, X, Y, 0.0, 1.2, 1.0, Rand(0.5, 1.6));
					}
				}
				for (int32 i = 0; i < 4; ++i)
				{
					ParkCar(Rand(-W * 0.5 + 1.2, W * 0.5 - 1.2), Front() + 2.6, true);
				}
			}
			else if (bShops)
			{
				ParkCar(Rand(-W * 0.3, W * 0.3), Back() - 2.6, true);
				Shrubs(3, -W * 0.5, W * 0.5, Back() - 3.0, Back());
			}
		}

		// ---------------------------------------------------------------- estilos

		void House()
		{
			const int32 Floors = H >= 8.5 ? 2 : 1;
			const double WallH = Floors * 3.0;
			const double RoofH = FMath::Clamp(H - WallH, 1.4, 3.5);
			const double Setback = Rand(1.0, FMath::Min(4.0, D * 0.25));
			const double BW = W * Rand(0.68, 0.95);
			const double BD = FMath::Max(4.5, FMath::Min(D - Setback - 1.0, D * Rand(0.42, 0.68)));
			const double X0 = Rand(-(W - BW) * 0.5, (W - BW) * 0.5);
			const double Y0 = Front() + Setback + BD * 0.5;
			Body(X0, Y0, 0.0, BW, BD, WallH);
			const bool bAlongX = BW >= BD ? Chance(0.8) : Chance(0.2);
			Gable(EShapeColor::Roof, X0, Y0, WallH, BW, BD, RoofH, bAlongX);

			const double Behind = Back() - (Y0 + BD * 0.5);
			if (Behind > 3.5 && Chance(0.6))
			{
				// Ala dos fundos, térrea, com o telhado atravessado.
				const double WW = Rand(3.0, BW * 0.7), WD = Rand(3.0, FMath::Min(7.0, Behind - 0.5));
				const double WX = X0 + (Chance(0.5) ? 1.0 : -1.0) * (BW - WW) * 0.5;
				const double WY = Y0 + BD * 0.5 + WD * 0.5;
				Body(WX, WY, 0.0, WW, WD, 3.0);
				if (Chance(0.6))
				{
					Gable(EShapeColor::Roof, WX, WY, 3.0, WW, WD, FMath::Min(RoofH, 2.0), !bAlongX);
				}
				else
				{
					Solid(EShapeColor::Trim, WX, WY, 3.0, WW + 0.2, WD + 0.2, 0.25);
				}
			}
			if (Setback > 2.2 && Chance(0.45))
			{
				// Varanda da frente: laje sobre dois pilares.
				const double PW = BW * Rand(0.4, 0.7), PD = FMath::Min(Setback - 0.6, 2.2);
				const double PX = X0 + Rand(-(BW - PW) * 0.5, (BW - PW) * 0.5);
				const double PY = Y0 - BD * 0.5 - PD * 0.5;
				Solid(EShapeColor::Roof, PX, PY, 2.6, PW, PD, 0.2);
				Solid(EShapeColor::Trim, PX - PW * 0.5 + 0.15, PY - PD * 0.5 + 0.15, 0.0, 0.2, 0.2, 2.6);
				Solid(EShapeColor::Trim, PX + PW * 0.5 - 0.15, PY - PD * 0.5 + 0.15, 0.0, 0.2, 0.2, 2.6);
			}
			if (Chance(0.4))
			{
				Solid(EShapeColor::Trim, X0 + Rand(-BW * 0.3, BW * 0.3), Y0 + Rand(-BD * 0.2, BD * 0.2), WallH, 0.6, 0.6, RoofH + 1.0);
			}
			if (W - BW > 3.4 && Chance(0.5))
			{
				// Garagem no lado que sobrou.
				const double GX = X0 > 0.0 ? -W * 0.5 + 1.6 : W * 0.5 - 1.6;
				const double GD = FMath::Min(5.5, BD);
				Body(GX, Front() + Setback + GD * 0.5, 0.0, 3.0, GD, 2.6, 0.f);
				Solid(EShapeColor::Trim, GX, Front() + Setback + GD * 0.5, 2.6, 3.2, GD + 0.2, 0.2);
				Solid(EShapeColor::Dark, GX, Front() + Setback - 0.05, 0.0, 2.4, 0.1, 2.2);
			}
			if (Chance(0.5))
			{
				// Muro baixo na frente, com o portão aberto.
				const double Gate = 1.4;
				const double Left = (W - Gate) * 0.5;
				Solid(EShapeColor::Trim, -W * 0.5 + Left * 0.5, Front() + 0.1, 0.0, Left, 0.15, 1.1);
				Solid(EShapeColor::Trim, W * 0.5 - Left * 0.5, Front() + 0.1, 0.0, Left, 0.15, 1.1);
			}
		}

		void Apartment()
		{
			const int32 Floors = FMath::Max(2, FMath::FloorToInt32((H - 1.0) / ShapeFloorM));
			const double Setback = Rand(0.0, FMath::Min(3.0, D * 0.15));
			const double BW = W - Rand(0.0, FMath::Min(2.0, W * 0.15));
			const double BD = D - Setback - Rand(0.0, FMath::Min(3.0, D * 0.15));
			const double X0 = Rand(-(W - BW) * 0.5, (W - BW) * 0.5);
			const double Y0 = Front() + Setback + BD * 0.5;
			const bool bCrown = Floors >= 4 && Chance(0.5);
			const int32 TopFloors = bCrown ? RandInt(1, 2) : 0;
			const double MainH = (Floors - TopFloors) * ShapeFloorM;
			Body(X0, Y0, 0.0, BW, BD, MainH);
			double RoofZ = MainH, RW = BW, RD = BD, RX = X0, RY = Y0;
			if (bCrown)
			{
				const double InsetY = Rand(1.2, 2.5), InsetX = Rand(0.0, 1.5);
				RW = BW - InsetX * 2.0;
				RD = BD - InsetY * 2.0;
				Parapet(X0, Y0, MainH, BW, BD, 1.0, 0.2);
				Body(RX, RY, MainH, RW, RD, TopFloors * ShapeFloorM);
				RoofZ = MainH + TopFloors * ShapeFloorM;
			}
			Parapet(RX, RY, RoofZ, RW, RD);
			const double FaceY = Y0 - BD * 0.5;
			if (Floors <= 10 && Chance(0.5))
			{
				// Varandas: uma laje por andar na fachada da rua.
				const double BalconyW = BW * Rand(0.45, 0.8);
				const double BalconyD = FMath::Min(1.2, Setback);
				const double BX = X0 + Rand(-(BW - BalconyW) * 0.5, (BW - BalconyW) * 0.5);
				for (int32 f = 1; f < Floors - TopFloors && BalconyD > 0.5; ++f)
				{
					Solid(EShapeColor::Trim, BX, FaceY - BalconyD * 0.5, f * ShapeFloorM - 0.15, BalconyW, BalconyD, 0.18);
					Solid(EShapeColor::Glass, BX, FaceY - BalconyD + 0.05, f * ShapeFloorM + 0.03, BalconyW, 0.08, 1.0);
				}
			}
			else if (Chance(0.5))
			{
				// Frisos verticais na fachada.
				const int32 Fins = RandInt(2, 4);
				for (int32 i = 0; i < Fins; ++i)
				{
					const double FX = X0 - BW * 0.5 + BW * (i + 0.5) / Fins;
					Solid(EShapeColor::Trim, FX, FaceY + 0.2, ShapeFloorM, 0.4, 0.4, MainH - ShapeFloorM);
				}
			}
			if (Setback > 1.6 && Chance(0.6))
			{
				// Marquise na entrada.
				Solid(EShapeColor::Trim, X0 + Rand(-BW * 0.25, BW * 0.25), FaceY - 0.75, 2.9, 2.6, 1.5, 0.2);
			}
			// Caixa d'água e casa de máquinas no telhado.
			const double CoreW = FMath::Min(RW - 1.0, Rand(2.0, 3.6)), CoreD = FMath::Min(RD - 1.0, Rand(2.0, 3.0));
			Solid(EShapeColor::Trim, RX + Rand(-(RW - CoreW) * 0.3, (RW - CoreW) * 0.3), RY + (RD - CoreD) * 0.25, RoofZ, CoreW, CoreD, Rand(2.2, 3.0));
			RoofUnits(RX, RY - RD * 0.2, RoofZ, RW, RD * 0.5, RandInt(0, 3));
		}

		void Tower()
		{
			const double PodiumH = 2 * ShapeFloorM;
			const double PW = W - 0.6, PD = D - Rand(0.0, 2.0);
			const double PY = Front() + PD * 0.5;
			Body(0.0, PY, 0.0, PW, PD, PodiumH, 2.f);
			const double TW = W * Rand(0.6, 0.85), TD = D * Rand(0.5, 0.75);
			const double TX = Rand(-(PW - TW) * 0.5, (PW - TW) * 0.5);
			const double TY = PY + Rand(-(PD - TD) * 0.5, (PD - TD) * 0.5);
			const bool bGlass = Chance(0.35);
			const EShapeColor TowerColor = bGlass ? EShapeColor::Glass : EShapeColor::Wall;
			const float TowerWindows = bGlass ? 2.f : 1.f;
			const double CrownH = Rand(2.5, 5.0);
			const double TowerTop = FMath::Max(PodiumH + ShapeFloorM * 3.0, H - CrownH);
			double UW = TW, UD = TD, Z = PodiumH;
			if (Chance(0.4))
			{
				// Recuo no meio da torre.
				const double Split = PodiumH + (TowerTop - PodiumH) * Rand(0.55, 0.75);
				Body(TX, TY, Z, TW, TD, Split - Z, TowerWindows, TowerColor);
				UW = TW - Rand(1.0, 2.0) * 2.0;
				UD = TD - Rand(1.0, 2.0) * 2.0;
				Z = Split;
			}
			Body(TX, TY, Z, UW, UD, TowerTop - Z, TowerWindows, TowerColor);
			if (Chance(0.3))
			{
				for (const double Side : { -1.0, 1.0 })
				{
					Solid(EShapeColor::Trim, TX + Side * (TW * 0.5 - 0.2), TY - TD * 0.5 - 0.2, PodiumH, 0.4, 0.4, TowerTop - PodiumH);
				}
			}
			// Coroa: um bloco menor ou uma moldura, às vezes com antena.
			if (Chance(0.5))
			{
				Body(TX, TY, TowerTop, UW * 0.7, UD * 0.7, FMath::Min(CrownH, H - TowerTop), TowerWindows, TowerColor);
			}
			else
			{
				Parapet(TX, TY, TowerTop, UW, UD, FMath::Min(CrownH * 0.5, 1.8), 0.4);
				Solid(EShapeColor::Trim, TX, TY, TowerTop, UW * 0.4, UD * 0.4, CrownH * 0.6);
			}
			if (Chance(0.35))
			{
				Solid(EShapeColor::Metal, TX + UW * 0.2, TY, H, 0.25, 0.25, Rand(4.0, 8.0));
			}
			Parapet(0.0, PY, PodiumH, PW, PD, 0.9);
			if (Chance(0.4))
			{
				// Teto verde no pódio, atrás da torre.
				const double GreenD = PY + PD * 0.5 - (TY + TD * 0.5) - 0.6;
				if (GreenD > 1.5)
				{
					Solid(EShapeColor::Crop, 0.0, TY + TD * 0.5 + GreenD * 0.5 + 0.3, PodiumH, PW - 1.0, GreenD, 0.3);
				}
			}
			RoofUnits(TX, TY, TowerTop, UW, UD, RandInt(1, 3));
		}

		void Shop()
		{
			const int32 Floors = H >= 8.0 ? 2 : 1;
			const double FloorH = 3.3;
			const double WallH = Floors * FloorH;
			const double ParapetH = FMath::Clamp(H - WallH, 0.6, 1.4);
			const bool bAwning = Chance(0.75);
			const double AwningD = Rand(1.2, 1.8);
			const double Setback = bAwning ? AwningD + 0.1 : Rand(0.0, 1.0);
			const double BW = W - Rand(0.0, 1.0);
			const double BD = FMath::Min(D - Setback, D * Rand(0.6, 0.9));
			const double Y0 = Front() + Setback + BD * 0.5;
			Body(0.0, Y0, 0.0, BW, BD, FloorH, 2.f);
			if (Floors == 2)
			{
				Body(0.0, Y0, FloorH, BW, BD, FloorH);
			}
			Parapet(0.0, Y0, WallH, BW, BD, ParapetH);
			if (bAwning)
			{
				Solid(EShapeColor::Accent, 0.0, Y0 - BD * 0.5 - AwningD * 0.5, 2.8, BW * Rand(0.7, 0.95), AwningD, 0.2, FRotator(0.0, 0.0, -8.0));
			}
			// Letreiro na beira do telhado.
			Solid(Chance(0.6) ? EShapeColor::Accent : EShapeColor::Trim, 0.0, Y0 - BD * 0.5 + 0.2, WallH, BW * Rand(0.45, 0.8), 0.25, Rand(0.9, 1.5));
			RoofUnits(0.0, Y0 + BD * 0.15, WallH, BW, BD * 0.6, RandInt(1, 2));
			const double Yard = Back() - (Y0 + BD * 0.5);
			if (Yard > 3.0 && Chance(0.5))
			{
				Body(Rand(-BW * 0.25, BW * 0.25), Back() - Yard * 0.5, 0.0, BW * 0.4, FMath::Min(Yard - 0.6, 4.0), 2.8, 0.f);
			}
		}

		/** Estacionamento na frente; devolve a profundidade usada. */
		double Parking(double Fraction)
		{
			const double PD = D * Fraction;
			Solid(EShapeColor::Pavement, 0.0, Front() + PD * 0.5, 0.0, W, PD, 0.06);
			ParkingLines(0.0, Front() + PD * 0.5, W - 1.0, PD);
			return PD;
		}

		void Market()
		{
			const double PD = Parking(Rand(0.25, 0.4));
			const double WallH = FMath::Max(4.5, H - 1.0);
			const double BW = W - Rand(0.5, 2.0), BD = D - PD - Rand(0.5, 2.0);
			const double Y0 = Front() + PD + BD * 0.5;
			Body(0.0, Y0, 0.0, BW, BD, WallH, 0.f);
			const double FaceY = Y0 - BD * 0.5;
			Body(0.0, FaceY - 0.3, 0.0, BW * Rand(0.4, 0.6), 0.8, 3.6, 2.f, EShapeColor::Glass);
			Solid(EShapeColor::Accent, 0.0, FaceY - 1.3, 3.8, BW * Rand(0.5, 0.65), 2.4, 0.3);
			Parapet(0.0, Y0, WallH, BW, BD, 1.0);
			Solid(EShapeColor::Accent, Rand(-BW * 0.2, BW * 0.2), FaceY + 0.2, WallH, BW * 0.35, 0.3, 1.6);
			RoofUnits(0.0, Y0, WallH, BW, BD, RandInt(3, 6));
			if (Chance(0.4))
			{
				for (int32 i = 0; i < 3; ++i)
				{
					Solid(EShapeColor::Glass, -BW * 0.25 + i * BW * 0.25, Y0 + BD * 0.1, WallH, 1.2, BD * 0.4, 0.4);
				}
			}
		}

		void Office()
		{
			const bool bGlass = Chance(0.5);
			const EShapeColor Color = bGlass ? EShapeColor::Glass : EShapeColor::Wall;
			const float Windows = Chance(0.7) ? 2.f : 1.f;
			const int32 Floors = FMath::Max(2, FMath::FloorToInt32((H - 1.0) / ShapeFloorM));
			const double Setback = Rand(1.4, FMath::Min(3.0, D * 0.2));
			const double BW = W - Rand(0.0, 1.0), BD = D - Setback - Rand(0.0, 2.0);
			const double Y0 = Front() + Setback + BD * 0.5;
			// Térreo recuado com loja; o resto da torre por cima.
			Body(0.0, Y0 + 0.6, 0.0, BW - 0.8, BD - 1.2, ShapeFloorM, 2.f);
			Body(0.0, Y0, ShapeFloorM, BW, BD, (Floors - 1) * ShapeFloorM, Windows, Color);
			Solid(EShapeColor::Accent, 0.0, Y0 - BD * 0.5 - 0.5, 2.8, BW * 0.8, 1.2, 0.2);
			Parapet(0.0, Y0, Floors * ShapeFloorM, BW, BD, 0.8);
			RoofUnits(0.0, Y0, Floors * ShapeFloorM, BW, BD, RandInt(1, 3));
			if (Chance(0.5))
			{
				Solid(EShapeColor::Accent, 0.0, Y0 - BD * 0.5 + 0.2, Floors * ShapeFloorM, BW * 0.6, 0.3, 1.4);
			}
		}

		void Mall()
		{
			const double PD = Parking(Rand(0.2, 0.3));
			const double PodiumH = 2.5 * ShapeFloorM;
			const double BW = W - 1.0, BD = D - PD - 1.0;
			const double Y0 = Front() + PD + BD * 0.5;
			Body(0.0, Y0, 0.0, BW, BD, PodiumH, 0.f);
			const double FaceY = Y0 - BD * 0.5;
			Body(Rand(-BW * 0.2, BW * 0.2), FaceY - 0.4, 0.0, BW * 0.35, 1.0, PodiumH - 1.0, 2.f, EShapeColor::Glass);
			Parapet(0.0, Y0, PodiumH, BW, BD, 1.0);
			// Bloco de escritórios sobre parte do pódio.
			const double OW = BW * Rand(0.3, 0.45), OD = BD * Rand(0.3, 0.45);
			const double OX = (Chance(0.5) ? 1.0 : -1.0) * (BW - OW) * 0.5 * Rand(0.4, 0.9);
			const double OY = Y0 + (BD - OD) * 0.5 * Rand(0.0, 0.8);
			Body(OX, OY, PodiumH, OW, OD, H - PodiumH - 1.0, 2.f, Chance(0.6) ? EShapeColor::Glass : EShapeColor::Wall);
			Parapet(OX, OY, H - 1.0, OW, OD, 1.0);
			// Clarabóia de vidro do átrio.
			Solid(EShapeColor::Glass, -OX * 0.6, Y0 - BD * 0.1, PodiumH, BW * 0.25, BD * 0.3, 1.6);
			for (int32 i = 0; i < 2; ++i)
			{
				Solid(EShapeColor::Accent, (i == 0 ? -1.0 : 1.0) * BW * 0.3, FaceY + 0.2, PodiumH, BW * 0.18, 0.3, 1.8);
			}
			RoofUnits(0.0, Y0 + BD * 0.25, PodiumH, BW, BD * 0.4, RandInt(3, 6));
		}

		/** Galpão: corpo sem janela, telhado de três jeitos, portas de carga na frente. Devolve o retângulo do salão. */
		FBox2D Hall(double WidthFraction, double DepthFraction, double MaxH)
		{
			const double BW = W * WidthFraction, BD = D * DepthFraction;
			const double X0 = Rand(-(W - BW) * 0.5, (W - BW) * 0.5);
			const double Y0 = Back() - BD * 0.5 - Rand(0.0, FMath::Max(0.0, D - BD) * 0.3);
			const int32 RoofKind = Random.RandRange(0, 2);
			const double RoofH = RoofKind == 2 ? 0.0 : Rand(1.2, 2.4);
			const double WallH = FMath::Max(3.5, MaxH - RoofH);
			Body(X0, Y0, 0.0, BW, BD, WallH, 0.f);
			if (RoofKind == 0)
			{
				Gable(Chance(0.5) ? EShapeColor::Metal : EShapeColor::Roof, X0, Y0, WallH, BW, BD, RoofH, BW > BD ? Chance(0.3) : Chance(0.7));
			}
			else if (RoofKind == 1)
			{
				Sawtooth(EShapeColor::Metal, X0, Y0, WallH, BW, BD, FMath::Clamp(FMath::RoundToInt32(BD / 5.0), 2, 7), RoofH);
			}
			else
			{
				Parapet(X0, Y0, WallH, BW, BD, 0.7);
				for (int32 i = 0, Vents = RandInt(2, 5); i < Vents; ++i)
				{
					Cylinder(EShapeColor::Metal, X0 + Rand(-BW * 0.35, BW * 0.35), Y0 + Rand(-BD * 0.35, BD * 0.35), WallH, 0.7, 1.2);
				}
			}
			const double FaceY = Y0 - BD * 0.5;
			for (int32 i = 0, Doors = RandInt(1, 3); i < Doors; ++i)
			{
				Solid(EShapeColor::Dark, X0 - BW * 0.5 + BW * (i + 0.5) / Doors, FaceY - 0.05, 0.0, FMath::Min(3.2, BW / Doors - 0.6), 0.12, FMath::Min(3.6, WallH - 0.6));
			}
			const double YardD = FaceY - Front();
			if (YardD > 1.0)
			{
				Solid(EShapeColor::Pavement, 0.0, Front() + YardD * 0.5, 0.0, W, YardD, 0.05);
			}
			return FBox2D(FVector2D(X0 - BW * 0.5, Y0 - BD * 0.5), FVector2D(X0 + BW * 0.5, Y0 + BD * 0.5));
		}

		void Warehouse()
		{
			const FBox2D Area = Hall(Rand(0.7, 0.95), Rand(0.6, 0.85), H);
			const double FreeFront = Area.Min.Y - Front();
			if (FreeFront > 4.0 && Chance(0.5))
			{
				// Escritório na frente, com janela.
				const double OW = FMath::Min(W * 0.35, 8.0);
				const double OX = (Chance(0.5) ? -1.0 : 1.0) * (W - OW) * 0.5;
				const double OD = FMath::Min(4.0, FreeFront - 0.5);
				Body(OX, Area.Min.Y - OD * 0.5 - 0.1, 0.0, OW, OD, ShapeFloorM);
				Solid(EShapeColor::Trim, OX, Area.Min.Y - OD * 0.5 - 0.1, ShapeFloorM, OW + 0.2, OD + 0.2, 0.25);
			}
			if (Chance(0.5))
			{
				// Pilha de caixas no pátio.
				const double Px = Rand(-W * 0.35, W * 0.35);
				for (int32 i = 0, Crates = RandInt(2, 4); i < Crates; ++i)
				{
					Solid(EShapeColor::Wood, Px + i * 1.3 - Crates * 0.6, Front() + 1.2, 0.0, 1.1, 1.1, 1.1);
				}
			}
		}

		void Factory()
		{
			const FBox2D Area = Hall(Rand(0.55, 0.8), Rand(0.5, 0.7), H * Rand(0.7, 0.9));
			// Bloco de escritórios encostado no salão, do lado com mais espaço.
			const double LeftFree = Area.Min.X + W * 0.5, RightFree = W * 0.5 - Area.Max.X;
			const bool bLeft = LeftFree > RightFree;
			const double OW = FMath::Min(FMath::Max(LeftFree, RightFree) - 0.4, Rand(5.0, 9.0));
			if (OW > 3.0)
			{
				const double OX = bLeft ? Area.Min.X - OW * 0.5 - 0.1 : Area.Max.X + OW * 0.5 + 0.1;
				const double OD = FMath::Min(7.0, Area.GetSize().Y);
				const int32 Floors = RandInt(1, FMath::Max(1, FMath::FloorToInt32(H * 0.6 / ShapeFloorM)));
				Body(OX, Area.Min.Y + OD * 0.5, 0.0, OW, OD, Floors * ShapeFloorM);
				Parapet(OX, Area.Min.Y + OD * 0.5, Floors * ShapeFloorM, OW, OD, 0.7);
			}
			// Chaminés.
			if (Chance(0.7))
			{
				for (int32 i = 0, Stacks = RandInt(1, 2); i < Stacks; ++i)
				{
					const double Diameter = Rand(1.2, 2.2);
					Cylinder(i == 0 ? EShapeColor::Trim : EShapeColor::Dark, Area.Max.X - Diameter - i * 3.0, Area.Max.Y - Diameter, 0.0, Diameter, H * Rand(1.4, 2.0));
				}
			}
			// Tanques no pátio.
			const double YardD = Area.Min.Y - Front();
			for (int32 i = 0, Tanks = YardD > 6.0 ? RandInt(1, 3) : 0; i < Tanks; ++i)
			{
				const double Diameter = FMath::Min(YardD - 1.0, Rand(3.0, 5.0));
				const double TX = -W * 0.5 + Diameter * 0.5 + 0.5 + i * (Diameter + 0.8);
				if (TX + Diameter * 0.5 > W * 0.5 - 0.5)
				{
					break;
				}
				Cylinder(EShapeColor::Metal, TX, Front() + 0.5 + Diameter * 0.5, 0.0, Diameter, Rand(4.0, 8.0));
			}
		}

		void Farm()
		{
			// Lavoura: faixas ao longo da profundidade, cada uma num tom.
			const int32 Strips = RandInt(4, 8);
			const double FieldD = D * Rand(0.55, 0.7);
			const double FieldY = Back() - FieldD * 0.5;
			for (int32 i = 0; i < Strips; ++i)
			{
				Solid(EShapeColor::Crop, -W * 0.5 + W * (i + 0.5) / Strips, FieldY, 0.0, W / Strips - 0.3, FieldD - 0.4, 0.25);
			}
			// Casa da fazenda e celeiro na frente.
			const double HouseW = Rand(6.0, 8.0), HouseD = Rand(5.0, 7.0);
			const double HouseX = -W * 0.5 + HouseW * 0.5 + 1.0;
			const double HouseY = Front() + HouseD * 0.5 + 1.5;
			Body(HouseX, HouseY, 0.0, HouseW, HouseD, 3.0);
			Gable(EShapeColor::Roof, HouseX, HouseY, 3.0, HouseW, HouseD, 1.8, true);
			const double BarnW = Rand(7.0, 9.0), BarnD = FMath::Max(3.0, FMath::Min(Rand(8.0, 11.0), D - FieldD - 1.5));
			const double BarnX = W * 0.5 - BarnW * 0.5 - 1.0;
			Body(BarnX, Front() + BarnD * 0.5 + 0.8, 0.0, BarnW, BarnD, 4.0, 0.f, EShapeColor::Wood);
			Gable(EShapeColor::Roof, BarnX, Front() + BarnD * 0.5 + 0.8, 4.0, BarnW, BarnD, 2.5, false);
			for (int32 i = 0, Silos = RandInt(1, 3); i < Silos; ++i)
			{
				const double SX = BarnX - BarnW * 0.5 - 2.0 - i * 3.4;
				if (SX - 1.5 < HouseX + HouseW * 0.5)
				{
					break;
				}
				const double SiloH = Rand(7.0, 10.0);
				Cylinder(EShapeColor::Metal, SX, Front() + 2.5, 0.0, 3.0, SiloH);
				Cylinder(EShapeColor::Trim, SX, Front() + 2.5, SiloH, 2.0, 0.8);
			}
		}

		void Sawmill()
		{
			const double ShedW = W * Rand(0.5, 0.7), ShedD = D * Rand(0.35, 0.5);
			const double ShedX = Rand(-(W - ShedW) * 0.5, (W - ShedW) * 0.5);
			const double ShedY = Back() - ShedD * 0.5 - 0.5;
			const double WallH = FMath::Max(3.5, H - 2.5);
			Body(ShedX, ShedY, 0.0, ShedW, ShedD, WallH, 0.f, EShapeColor::Wood);
			Gable(EShapeColor::Metal, ShedX, ShedY, WallH, ShedW, ShedD, 2.0, ShedW >= ShedD);
			const double YardD = ShedY - ShedD * 0.5 - Front();
			Solid(EShapeColor::Pavement, 0.0, Front() + YardD * 0.5, 0.0, W, YardD, 0.05);
			// Pilhas de toras deitadas, em pirâmide.
			for (int32 Pile = 0, Piles = RandInt(2, 3); Pile < Piles; ++Pile)
			{
				const double Length = FMath::Min(W * 0.4, Rand(4.0, 6.0));
				const double Diameter = Rand(0.5, 0.7);
				const double PX = -W * 0.5 + Length * 0.5 + 0.5 + Pile * (W - Length - 1.0) / FMath::Max(1, Piles - 1);
				const double PY = Front() + 2.2 + Random.RandRange(0, 1) * FMath::Max(0.0, YardD - 5.0);
				const int32 Base = RandInt(3, 5);
				for (int32 Row = 0; Row < Base; ++Row)
				{
					for (int32 Log = 0; Log < Base - Row; ++Log)
					{
						LyingCylinder(EShapeColor::Wood, PX, PY + (Log - (Base - Row - 1) * 0.5) * Diameter, Row * Diameter * 0.85, Diameter, Length);
					}
				}
			}
		}

		void Mine()
		{
			// Torre do poço: quatro pernas, a caixa de cima e a roda.
			const double Span = Rand(3.0, 4.0);
			const double TowerH = FMath::Max(6.0, H - 1.0);
			const double TX = Rand(-W * 0.2, W * 0.2), TY = Back() - Span * 0.5 - 2.0;
			for (const FVector2D Corner : { FVector2D(-1, -1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(1, 1) })
			{
				Solid(EShapeColor::Metal, TX + Corner.X * Span * 0.5, TY + Corner.Y * Span * 0.5, 0.0, 0.3, 0.3, TowerH);
			}
			Solid(EShapeColor::Metal, TX, TY, TowerH, Span + 0.6, Span + 0.6, 1.0);
			FShapePiece& Wheel = Add(EShapeKind::Cylinder, EShapeColor::Dark, TX, TY, TowerH + 1.0, 2.4, 2.4, 0.3, FRotator(0.0, 0.0, 90.0));
			Wheel.Center.Z = TowerH + 1.0 + 1.2;
			// Casa de máquinas e o monte de minério.
			const double HX = -W * 0.5 + 3.5, HY = Front() + 3.0;
			Body(HX, HY, 0.0, 5.0, 4.0, 3.5, 0.f);
			Gable(EShapeColor::Metal, HX, HY, 3.5, 5.0, 4.0, 1.4, true);
			const double HeapX = W * 0.5 - 3.5, HeapY = Front() + 3.5;
			Add(EShapeKind::Gable, EShapeColor::Dark, HeapX, HeapY, 0.0, 5.0, 5.0, 2.5);
			Add(EShapeKind::Gable, EShapeColor::Dark, HeapX, HeapY, 0.0, 5.0, 5.0, 2.5, FRotator(0.0, 90.0, 0.0));
			// Esteira subindo do monte para a torre.
			const FVector2D From(HeapX, HeapY), To(TX, TY - Span * 0.5);
			const double Run = FVector2D::Distance(From, To);
			const double Rise = FMath::Min(TowerH * 0.6, 4.5);
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y - From.Y, To.X - From.X));
			const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Rise, Run));
			FShapePiece& Belt = Solid(EShapeColor::Metal, (From.X + To.X) * 0.5, (From.Y + To.Y) * 0.5, 0.0, FMath::Sqrt(Run * Run + Rise * Rise), 0.8, 0.3, FRotator(Pitch, Yaw, 0.0));
			Belt.Center.Z = Rise * 0.5 + 0.6;
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W, D, 0.04);
		}

		void OilWell()
		{
			const double BX = Rand(-W * 0.15, W * 0.15), BY = Front() + D * Rand(0.3, 0.45);
			Solid(EShapeColor::Dark, BX, BY, 0.0, 5.5, 1.6, 0.5);
			const double FrameH = Rand(3.2, 4.0);
			Solid(EShapeColor::Metal, BX, BY - 0.5, 0.5, 0.25, 0.25, FrameH, FRotator(0.0, 0.0, 14.0));
			Solid(EShapeColor::Metal, BX, BY + 0.5, 0.5, 0.25, 0.25, FrameH, FRotator(0.0, 0.0, -14.0));
			const double Tilt = Rand(-12.0, 12.0);
			FShapePiece& Beam = Solid(EShapeColor::Accent, BX, BY, 0.0, 5.0, 0.45, 0.5, FRotator(Tilt, 0.0, 0.0));
			Beam.Center.Z = 0.5 + FrameH + 0.25;
			const double HeadX = BX - 2.5 * FMath::Cos(FMath::DegreesToRadians(Tilt));
			const double HeadZ = 0.5 + FrameH + 2.5 * FMath::Sin(FMath::DegreesToRadians(Tilt));
			FShapePiece& Head = Solid(EShapeColor::Accent, HeadX, BY, 0.0, 0.7, 0.5, 1.4);
			Head.Center.Z = HeadZ - 0.4;
			Solid(EShapeColor::Dark, BX + 2.0, BY, 0.5, 1.0, 1.0, 1.2);
			// Casinha de controle na frente.
			Body(W * 0.5 - 1.6, Front() + 1.6, 0.0, 2.4, 2.4, 2.6, 0.f);
			Solid(EShapeColor::Trim, W * 0.5 - 1.6, Front() + 1.6, 2.6, 2.7, 2.7, 0.2);
			for (int32 i = 0, Tanks = RandInt(1, 2); i < Tanks; ++i)
			{
				const double TankX = -W * 0.5 + 2.0 + i * 3.6;
				if (TankX + 1.5 > W * 0.5)
				{
					break;
				}
				Cylinder(EShapeColor::Metal, TankX, Back() - 2.2, 0.0, 3.0, Rand(3.5, 5.0));
			}
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W, D, 0.04);
		}

		void Civic()
		{
			const double Setback = Rand(2.5, FMath::Max(2.6, D * 0.25));
			const double BW = W - Rand(0.5, 2.0), BD = FMath::Max(4.0, D - Setback - Rand(0.5, 2.0));
			const double Y0 = Front() + Setback + BD * 0.5;
			const double WallH = FMath::Max(3.5, H - 1.0);
			Body(0.0, Y0, 0.0, BW, BD, WallH);
			Parapet(0.0, Y0, WallH, BW, BD, 1.0);
			// Pórtico na entrada: colunas e laje.
			const double PortW = FMath::Min(BW * 0.5, Rand(4.0, 8.0));
			const double PortD = FMath::Min(Setback - 0.5, 2.0);
			const int32 Columns = PortW > 6.0 ? 4 : 2;
			for (int32 i = 0; i < Columns; ++i)
			{
				Solid(EShapeColor::Trim, -PortW * 0.5 + 0.25 + (PortW - 0.5) * i / (Columns - 1), Y0 - BD * 0.5 - PortD + 0.25, 0.0, 0.4, 0.4, 3.4);
			}
			Solid(EShapeColor::Trim, 0.0, Y0 - BD * 0.5 - PortD * 0.5, 3.4, PortW + 0.4, PortD + 0.2, 0.35);
			// Mastro com a bandeira.
			const double FlagX = BW * 0.5 - 0.5;
			Solid(EShapeColor::Metal, FlagX, Front() + 0.6, 0.0, 0.12, 0.12, WallH + 3.0);
			Solid(EShapeColor::Accent, FlagX - 0.7, Front() + 0.6, WallH + 2.0, 1.3, 0.05, 0.85);
			RoofUnits(0.0, Y0, WallH, BW, BD, RandInt(1, 3));
		}

		void Box()
		{
			Body(0.0, 0.0, 0.0, W, D, H);
		}

		// ------------------------------------------------- estilos do M14 (classes e níveis)

		/** Cabana (baixa, nível 1): um cômodo de madeira, telhado baixo, às vezes um alpendre e uma horta. */
		void Cabin()
		{
			const double BW = FMath::Min(W - 1.0, Rand(4.5, 6.0)), BD = FMath::Min(D * 0.45, Rand(4.0, 5.5));
			const double X0 = Rand(-(W - BW) * 0.5, (W - BW) * 0.5);
			const double Y0 = Front() + Rand(1.5, 3.0) + BD * 0.5;
			const double WallH = 2.6;
			Body(X0, Y0, 0.0, BW, BD, WallH, 1.f, EShapeColor::Wood);
			Gable(EShapeColor::Roof, X0, Y0, WallH, BW, BD, FMath::Clamp(H - WallH, 1.0, 1.8), true);
			if (Chance(0.6))
			{
				// Alpendre de tábuas com dois esteios.
				const double PD = 1.4;
				Solid(EShapeColor::Wood, X0, Y0 - BD * 0.5 - PD * 0.5, 2.2, BW * 0.8, PD, 0.12);
				for (const double Side : { -1.0, 1.0 })
				{
					Solid(EShapeColor::Wood, X0 + Side * BW * 0.35, Y0 - BD * 0.5 - PD + 0.1, 0.0, 0.15, 0.15, 2.2);
				}
			}
			const double Behind = Back() - (Y0 + BD * 0.5);
			if (Behind > 3.0 && Chance(0.7))
			{
				// Horta nos fundos, em canteiros.
				const int32 Beds = RandInt(2, 4);
				const double BedW = FMath::Min(W - 1.0, 5.0) / Beds;
				for (int32 i = 0; i < Beds; ++i)
				{
					Solid(EShapeColor::Crop, -W * 0.5 + 0.8 + BedW * (i + 0.5), Back() - Behind * 0.5, 0.0, BedW * 0.7, FMath::Min(Behind - 1.0, 5.0), 0.25);
				}
			}
			if (Chance(0.5))
			{
				// Cerca baixa de madeira na frente.
				Solid(EShapeColor::Wood, 0.0, Front() + 0.1, 0.0, W - 0.4, 0.08, 0.9);
			}
		}

		/** Mansão (alta): casa larga em L com telhados, piscina e jardim nos fundos, muro e entrada de carro. */
		void Mansion()
		{
			const int32 Floors = H >= 10.5 ? 2 : 1;
			const double WallH = Floors * 3.4;
			const double RoofH = FMath::Clamp(H - WallH, 1.6, 3.2);
			const double Setback = Rand(3.0, FMath::Min(7.0, D * 0.25));
			const double BW = W * Rand(0.55, 0.75), BD = D * Rand(0.3, 0.4);
			const double X0 = Rand(-(W - BW) * 0.25, (W - BW) * 0.25);
			const double Y0 = Front() + Setback + BD * 0.5;
			Body(X0, Y0, 0.0, BW, BD, WallH);
			Gable(EShapeColor::Roof, X0, Y0, WallH, BW, BD, RoofH, true);
			// Ala lateral para os fundos (o L).
			const double AW = BW * Rand(0.3, 0.45), AD = BD * Rand(0.6, 1.0);
			const double AX = X0 + (Chance(0.5) ? 1.0 : -1.0) * (BW - AW) * 0.5;
			const double AY = Y0 + BD * 0.5 + AD * 0.5;
			Body(AX, AY, 0.0, AW, AD, 3.4);
			Gable(EShapeColor::Roof, AX, AY, 3.4, AW, AD, FMath::Min(RoofH, 2.2), false);
			// Pórtico de entrada com colunas.
			const double PW = FMath::Min(BW * 0.35, 6.0);
			Solid(EShapeColor::Trim, X0, Y0 - BD * 0.5 - 1.0, WallH - 0.3, PW, 2.0, 0.3);
			for (const double Side : { -1.0, 1.0 })
			{
				Add(EShapeKind::Cylinder, EShapeColor::Trim, X0 + Side * (PW * 0.5 - 0.3), Y0 - BD * 0.5 - 1.8, 0.0, 0.4, 0.4, WallH - 0.3);
			}
			// Fundos: gramado, piscina com borda e um deque.
			const double YardY0 = Y0 + BD * 0.5 + 1.0;
			const double YardD = Back() - YardY0 - 0.5;
			if (YardD > 4.0)
			{
				Solid(EShapeColor::Crop, 0.0, YardY0 + YardD * 0.5, 0.0, W - 1.0, YardD, 0.06);
				const double PoolW = FMath::Min(W * 0.4, 12.0), PoolD = FMath::Min(YardD * 0.5, 6.0);
				const double PoolX = -AX * 0.4, PoolY = YardY0 + YardD * 0.5;
				Solid(EShapeColor::Trim, PoolX, PoolY, 0.0, PoolW + 1.2, PoolD + 1.2, 0.12);
				Solid(EShapeColor::Glass, PoolX, PoolY, 0.0, PoolW, PoolD, 0.16);
				Solid(EShapeColor::Wood, PoolX + PoolW * 0.5 + 1.8, PoolY, 0.0, 2.4, PoolD, 0.2);
			}
			// Entrada de carro, muro alto e portão.
			const double DriveX = (X0 > 0.0 ? -1.0 : 1.0) * (W * 0.5 - 2.0);
			Solid(EShapeColor::Pavement, DriveX, Front() + Setback * 0.5, 0.0, 3.0, Setback, 0.05);
			const double Gate = 3.6;
			Solid(EShapeColor::Trim, -W * 0.5 + 0.1, 0.0, 0.0, 0.2, D - 0.4, 1.8);
			Solid(EShapeColor::Trim, W * 0.5 - 0.1, 0.0, 0.0, 0.2, D - 0.4, 1.8);
			// Muro da frente em dois trechos, com o vão do portão na entrada de carro.
			const double GateL = DriveX - Gate * 0.5, GateR = DriveX + Gate * 0.5;
			if (GateL > -W * 0.5 + 0.5)
			{
				Solid(EShapeColor::Trim, (-W * 0.5 + GateL) * 0.5, Front() + 0.1, 0.0, GateL + W * 0.5, 0.2, 1.8);
			}
			if (GateR < W * 0.5 - 0.5)
			{
				Solid(EShapeColor::Trim, (W * 0.5 + GateR) * 0.5, Front() + 0.1, 0.0, W * 0.5 - GateR, 0.2, 1.8);
			}
		}

		/** Conjunto habitacional (baixa, níveis 3 a 5): blocos iguais em fila, com caixa de escada e caixa d'água. */
		void Housing()
		{
			const int32 Floors = FMath::Max(3, FMath::FloorToInt32((H - 1.0) / ShapeFloorM));
			const double BlockD = FMath::Clamp(D * 0.28, 7.0, 10.0);
			const int32 Rows = FMath::Clamp(FMath::FloorToInt32((D - 2.0) / (BlockD + 5.0)), 1, 3);
			const double Gap = (D - Rows * BlockD) / (Rows + 1);
			const double BW = W - Rand(1.0, 2.5);
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				const double Y = Front() + Gap * (Row + 1) + BlockD * (Row + 0.5);
				const double FloorsH = Floors * ShapeFloorM;
				Body(0.0, Y, 0.0, BW, BlockD, FloorsH);
				Parapet(0.0, Y, FloorsH, BW, BlockD, 0.8, 0.2);
				// Caixa de escada saliente na frente de cada bloco, um pouco mais alta.
				const int32 Stairs = FMath::Max(1, FMath::FloorToInt32(BW / 14.0));
				for (int32 i = 0; i < Stairs; ++i)
				{
					const double SX = -BW * 0.5 + BW * (i + 0.5) / Stairs;
					Body(SX, Y - BlockD * 0.5 - 0.9, 0.0, 2.6, 1.8, FloorsH + 1.2, 0.f, EShapeColor::Trim);
				}
				Solid(EShapeColor::Trim, Rand(-BW * 0.3, BW * 0.3), Y, FloorsH, 3.0, 2.4, 2.4);
				// Varal e área de serviço: faixas finas na fachada dos fundos.
				for (int32 f = 1; f < Floors; ++f)
				{
					Solid(EShapeColor::Trim, 0.0, Y + BlockD * 0.5 + 0.1, f * ShapeFloorM - 0.1, BW * 0.9, 0.25, 0.12);
				}
			}
			// Pátio entre os blocos.
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.6, D - 0.6, 0.03);
		}

		// ------------------------------------------------- estilos do M15 (serviços)

		/** Usina a gás: casa de máquinas, chaminé redonda e dois tanques. */
		void GasPlant()
		{
			const double BW = W * 0.55, BD = D * 0.5;
			const double Y0 = Front() + 2.0 + BD * 0.5;
			Body(-W * 0.18, Y0, 0.0, BW, BD, FMath::Min(H * 0.45, 10.0), 0.f, EShapeColor::Metal);
			Sawtooth(EShapeColor::Roof, -W * 0.18, Y0, FMath::Min(H * 0.45, 10.0), BW, BD, 3, 1.4);
			Cylinder(EShapeColor::Trim, W * 0.28, Y0 - BD * 0.2, 0.0, 2.2, H);
			Solid(EShapeColor::Accent, W * 0.28, Y0 - BD * 0.2, H - 1.4, 2.4, 2.4, 0.5);
			for (const double Side : { -1.0, 1.0 })
			{
				Cylinder(EShapeColor::Metal, W * 0.25 + Side * 2.8, Back() - 4.5, 0.0, 4.2, 4.0);
			}
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.6, D - 0.6, 0.04);
		}

		/** Usina a carvão: galpão grande, duas chaminés altas de listras e o monte de carvão. */
		void CoalPlant()
		{
			const double BW = W * 0.62, BD = D * 0.45;
			const double Y0 = Front() + 2.0 + BD * 0.5;
			const double HallH = FMath::Min(H * 0.5, 13.0);
			Body(-W * 0.12, Y0, 0.0, BW, BD, HallH, 0.f, EShapeColor::Wall);
			Gable(EShapeColor::Roof, -W * 0.12, Y0, HallH, BW, BD, 2.0, true);
			for (const double X : { W * 0.25, W * 0.38 })
			{
				Cylinder(EShapeColor::Trim, X, Y0, 0.0, 2.8, H);
				for (int32 Band = 1; Band <= 2; ++Band)
				{
					Cylinder(EShapeColor::Accent, X, Y0, H - Band * 4.0, 2.95, 1.2);
				}
			}
			// Monte de carvão nos fundos, em degraus.
			for (int32 Step = 0; Step < 3; ++Step)
			{
				const double S = 1.0 - Step * 0.28;
				Solid(EShapeColor::Dark, -W * 0.15, Back() - D * 0.22, Step * 1.2, W * 0.5 * S, D * 0.3 * S, 1.2);
			}
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.6, D - 0.6, 0.04);
		}

		/** Usina solar: fileiras de painéis inclinados e a casinha do inversor. */
		void SolarFarm()
		{
			Solid(EShapeColor::Crop, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.05);
			const int32 Rows = FMath::Max(2, FMath::FloorToInt32((D - 4.0) / 4.0));
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				const double Y = Front() + 3.0 + Row * 4.0;
				Solid(EShapeColor::Metal, 0.0, Y + 0.6, 0.0, W - 3.0, 0.15, 1.2);
				Solid(EShapeColor::Glass, 0.0, Y, 1.0, W - 2.6, 2.6, 0.12, FRotator(25.0, 0.0, 0.0));
			}
			Body(W * 0.5 - 2.0, Front() + 1.6, 0.0, 2.4, 2.0, 2.6, 0.f, EShapeColor::Trim);
		}

		/** Usina eólica: duas torres com a nacele e três pás. */
		void WindFarm()
		{
			Solid(EShapeColor::Crop, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.05);
			const int32 Towers = W >= 14.0 ? 2 : 1;
			for (int32 i = 0; i < Towers; ++i)
			{
				const double X = Towers == 1 ? 0.0 : (i == 0 ? -W * 0.25 : W * 0.25);
				const double Y = Towers == 1 ? 0.0 : (i == 0 ? -D * 0.15 : D * 0.15);
				const double Hub = H - 4.0;
				Cylinder(EShapeColor::Trim, X, Y, 0.0, 1.2, Hub);
				Solid(EShapeColor::Trim, X, Y - 0.6, Hub - 0.8, 1.4, 3.0, 1.6);
				const double Spin = Rand(0.0, 120.0);
				for (int32 Blade = 0; Blade < 3; ++Blade)
				{
					const double Angle = Spin + Blade * 120.0;
					const double Rad = FMath::DegreesToRadians(Angle);
					const double Len = FMath::Min(9.0, Hub * 0.4);
					// Pá no plano XZ, girada em volta do eixo do rotor (Y).
					FShapePiece& P = Solid(EShapeColor::Trim, X + FMath::Sin(Rad) * Len * 0.5, Y - 2.2, Hub + FMath::Cos(Rad) * Len * 0.5 - Len * 0.5, 0.5, 0.15, Len,
						FRotator(0.0, 0.0, 0.0));
					P.Rotation = FRotator(-Angle, 0.0, 0.0);
				}
			}
		}

		/** Tratamento de esgoto: tanques redondos rasos e a casa de controle. */
		void Sewage()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.6, D - 0.6, 0.04);
			const double R = FMath::Min(W, D) * 0.22;
			for (int32 i = 0; i < 3; ++i)
			{
				const double X = -W * 0.25 + (i % 2) * W * 0.45;
				const double Y = Front() + D * 0.3 + (i / 2) * D * 0.4;
				Cylinder(EShapeColor::Trim, X, Y, 0.0, R * 2.0, 1.6);
				Cylinder(EShapeColor::Glass, X, Y, 0.0, R * 1.8, 1.7);
			}
			Body(W * 0.28, Back() - 4.0, 0.0, 5.0, 4.0, 4.0);
		}

		/** Hospital: bloco alto com ala baixa, cruz na fachada e heliponto no teto. */
		void Hospital()
		{
			const double BW = W - 2.0, BD = D * 0.45;
			const double Y0 = Front() + 4.0 + BD * 0.5;
			Body(0.0, Y0, 0.0, BW, BD, H, 1.f, EShapeColor::Trim);
			Body(-BW * 0.15, Y0 + BD * 0.5 + D * 0.18, 0.0, BW * 0.7, D * 0.32, 7.0);
			Parapet(0.0, Y0, H, BW, BD, 0.8);
			// Cruz vermelha na fachada da rua.
			Solid(EShapeColor::Accent, 0.0, Y0 - BD * 0.5 - 0.1, H - 5.0, 3.0, 0.2, 0.9);
			Solid(EShapeColor::Accent, 0.0, Y0 - BD * 0.5 - 0.1, H - 6.05, 0.9, 0.2, 3.0);
			Add(EShapeKind::Cylinder, EShapeColor::Pavement, 0.0, Y0, H, 7.0, 7.0, 0.15);
			Solid(EShapeColor::Trim, 0.0, Y0 - BD * 0.5 - 2.0, 3.0, BW * 0.4, 3.0, 0.3);
		}

		/** Aterro: monte em camadas com terra por cima e a balança na entrada. */
		void Landfill()
		{
			for (int32 Step = 0; Step < 4; ++Step)
			{
				const double S = 1.0 - Step * 0.2;
				Solid(Step == 3 ? EShapeColor::Crop : EShapeColor::Wood, 0.0, D * 0.05, Step * 1.3, (W - 2.0) * S, (D - 4.0) * S, 1.3);
			}
			Body(-W * 0.35, Front() + 1.8, 0.0, 3.0, 2.4, 2.8, 0.f);
			Solid(EShapeColor::Pavement, W * 0.1, Front() + 1.5, 0.0, 4.0, 2.4, 0.08);
		}

		/** Parque: gramado, caminhos em cruz, um lago e copas redondas. */
		void Park()
		{
			Solid(EShapeColor::Crop, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.08);
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, 1.6, D - 0.4, 0.1);
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, 1.6, 0.1);
			Add(EShapeKind::Cylinder, EShapeColor::Glass, W * 0.22, D * 0.22, 0.0, W * 0.25, D * 0.18, 0.14);
			const int32 Trees = RandInt(6, 10);
			for (int32 i = 0; i < Trees; ++i)
			{
				const double X = Rand(-W * 0.42, W * 0.42), Y = Rand(-D * 0.42, D * 0.42);
				if (FMath::Abs(X) < 1.5 || FMath::Abs(Y) < 1.5)
				{
					continue;
				}
				const double Crown = Rand(2.2, 3.6);
				Cylinder(EShapeColor::Wood, X, Y, 0.0, 0.35, Crown);
				Add(EShapeKind::Cylinder, EShapeColor::Crop, X, Y, Crown * 0.7, Crown, Crown, Crown * 0.9);
			}
			Solid(EShapeColor::Wood, -W * 0.25, -D * 0.25, 0.0, 2.0, 0.5, 0.5);
		}

		/** Posto de gasolina (M15): cobertura sobre pilares, bombas, loja de conveniência e o totem de preço. */
		void GasStation()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.06);
			const double CW = FMath::Min(W - 2.0, 10.0), CD = FMath::Min(D * 0.45, 7.0);
			const double CY = Front() + 1.5 + CD * 0.5;
			for (const double SX : { -1.0, 1.0 })
			{
				for (const double SY : { -1.0, 1.0 })
				{
					Solid(EShapeColor::Trim, SX * (CW * 0.5 - 0.6), CY + SY * (CD * 0.5 - 0.6), 0.0, 0.35, 0.35, 4.6);
				}
				Solid(EShapeColor::Metal, SX * CW * 0.2, CY, 0.0, 0.8, 1.6, 1.6);
				Solid(EShapeColor::Accent, SX * CW * 0.2, CY, 1.6, 0.85, 1.65, 0.25);
			}
			Solid(EShapeColor::Accent, 0.0, CY, 4.6, CW, CD, 0.6);
			Body(0.0, Back() - 3.0, 0.0, FMath::Min(W - 2.0, 8.0), 4.4, 3.4, 2.f);
			Solid(EShapeColor::Trim, 0.0, Back() - 3.0, 3.4, FMath::Min(W - 2.0, 8.0) + 0.3, 4.7, 0.3);
			Solid(EShapeColor::Metal, W * 0.5 - 0.8, Front() + 0.6, 0.0, 0.25, 0.25, 6.0);
			Solid(EShapeColor::Accent, W * 0.5 - 0.8, Front() + 0.6, 4.2, 1.6, 0.2, 2.0);
		}

		/** Garagem de ônibus (M16): pátio na frente com ônibus parados, galpão de telhado em dentes de serra e portões. */
		void BusDepot()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.06);
			const double HallD = D * 0.55;
			const double HallY = Back() - HallD * 0.5 - 0.5;
			const double HallW = W - 1.6;
			Body(0.0, HallY, 0.0, HallW, HallD, 6.5, 0.f);
			// Dentes de serra: faixas inclinadas com a parte de vidro virada para trás.
			const int32 Teeth = FMath::Max(2, FMath::RoundToInt32(HallD / 4.0));
			const double Tooth = HallD / Teeth;
			for (int32 t = 0; t < Teeth; ++t)
			{
				const double Y = HallY - HallD * 0.5 + Tooth * (t + 0.5);
				Solid(EShapeColor::Roof, 0.0, Y - Tooth * 0.15, 6.5, HallW, Tooth * 0.7, 1.2);
				Solid(EShapeColor::Glass, 0.0, Y + Tooth * 0.3, 6.5, HallW, 0.15, 1.2);
			}
			// Portões na fachada da frente do galpão.
			const int32 Doors = FMath::Max(2, FMath::FloorToInt32(HallW / 4.5));
			for (int32 d = 0; d < Doors; ++d)
			{
				const double X = -HallW * 0.5 + HallW * (d + 0.5) / Doors;
				Solid(EShapeColor::Dark, X, HallY - HallD * 0.5 - 0.05, 0.0, 3.4, 0.12, 4.2);
			}
			// Ônibus parados no pátio, em fila.
			const int32 Buses = FMath::Max(1, FMath::FloorToInt32((W - 2.0) / 3.6));
			for (int32 b = 0; b < Buses; ++b)
			{
				const double X = -(W - 2.0) * 0.5 + (W - 2.0) * (b + 0.5) / Buses;
				const double Y = Front() + 1.5 + 5.5;
				Solid(EShapeColor::Accent, X, Y, 0.3, 2.5, 11.0, 2.6);
				Solid(EShapeColor::Glass, X, Y, 1.6, 2.55, 10.0, 0.8);
				Solid(EShapeColor::Trim, X, Y, 2.9, 2.4, 10.6, 0.12);
			}
		}

		/** Escola (M17): prédio em L de dois andares, pátio com quadra pintada e o mastro da bandeira na frente. */
		void School()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.06);
			const double Floors = FMath::Max(2.0, FMath::RoundToDouble(H / 4.0));
			const double Wing = FMath::Min(8.0, D * 0.35);
			// Ala dos fundos, de lado a lado, e a ala lateral à esquerda.
			Body(0.0, Back() - Wing * 0.5 - 0.3, 0.0, W - 1.0, Wing, Floors * 3.4, 1.f);
			Body(-W * 0.5 + Wing * 0.5 + 0.5, (Front() + Back() - Wing) * 0.5, 0.0, Wing, D - Wing - 1.6, Floors * 3.4 - 1.0, 1.f);
			Solid(EShapeColor::Roof, 0.0, Back() - Wing * 0.5 - 0.3, Floors * 3.4, W - 0.8, Wing + 0.2, 0.3);
			// Quadra no pátio: piso colorido com as linhas.
			const double CourtW = FMath::Max(6.0, W - Wing - 4.0), CourtD = FMath::Max(5.0, D - Wing - 5.0);
			const double CourtX = (-W * 0.5 + Wing + 1.0 + W * 0.5 - 1.0) * 0.5;
			const double CourtY = (Front() + 1.5 + Back() - Wing - 1.0) * 0.5;
			Solid(EShapeColor::Accent, CourtX, CourtY, 0.06, CourtW, CourtD, 0.04);
			Solid(EShapeColor::Trim, CourtX, CourtY, 0.1, CourtW, 0.12, 0.02);
			Solid(EShapeColor::Trim, CourtX - CourtW * 0.5 + 0.3, CourtY, 0.1, 0.12, CourtD, 0.02);
			Solid(EShapeColor::Trim, CourtX + CourtW * 0.5 - 0.3, CourtY, 0.1, 0.12, CourtD, 0.02);
			for (const double Side : { -1.0, 1.0 })
			{
				Solid(EShapeColor::Metal, CourtX + Side * (CourtW * 0.5 - 0.6), CourtY, 0.0, 0.12, 0.12, 2.8);
				Solid(EShapeColor::Trim, CourtX + Side * (CourtW * 0.5 - 0.6), CourtY, 2.6, 0.1, 1.6, 1.0);
			}
			// Mastro com a bandeira.
			Solid(EShapeColor::Metal, W * 0.5 - 1.2, Front() + 1.0, 0.0, 0.15, 0.15, 8.0);
			Solid(EShapeColor::Accent, W * 0.5 - 1.2 + 0.6, Front() + 1.0, 6.8, 1.1, 0.05, 0.8);
		}

		/** Faculdade (M17): bloco largo com pórtico de colunas, escadaria e duas alas mais baixas. */
		void College()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.06);
			const double MainW = W * 0.5, MainD = D * 0.55;
			const double MainY = Back() - MainD * 0.5 - 1.0;
			Body(0.0, MainY, 0.0, MainW, MainD, H, 1.f);
			for (const double Side : { -1.0, 1.0 })
			{
				Body(Side * (MainW * 0.5 + W * 0.2 - 0.6), MainY + MainD * 0.1, 0.0, W * 0.4 - 1.2, MainD * 0.8, H * 0.6, 1.f);
			}
			// Pórtico: colunas, frontão e a escada.
			const double FrontY = MainY - MainD * 0.5 - 1.6;
			for (int32 c = 0; c < 6; ++c)
			{
				Cylinder(EShapeColor::Trim, -MainW * 0.4 + MainW * 0.8 * c / 5.0, FrontY, 0.6, 0.35, H * 0.7);
			}
			Solid(EShapeColor::Trim, 0.0, FrontY, H * 0.7 + 0.6, MainW * 0.9, 2.6, 1.0);
			for (int32 Step = 0; Step < 3; ++Step)
			{
				Solid(EShapeColor::Pavement, 0.0, FrontY - 1.0 - Step * 0.6, 0.0, MainW * 0.7, 0.6 + (2 - Step) * 1.2, 0.2 * (Step + 1));
			}
			// Gramado na frente.
			Solid(EShapeColor::Crop, 0.0, Front() + 2.5, 0.07, W * 0.8, 3.5, 0.03);
		}

		/** Universidade (M17): vários prédios em volta de um gramado central, com a torre do relógio. */
		void University()
		{
			Solid(EShapeColor::Crop, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.05);
			const double LawnW = W * 0.4, LawnD = D * 0.4;
			// Caminhos em cruz no gramado.
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.06, 2.0, D - 1.0, 0.03);
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.06, W - 1.0, 2.0, 0.03);
			const double BH = H * 0.65;
			// Quatro prédios nos cantos e um comprido no fundo.
			for (const double SX : { -1.0, 1.0 })
			{
				for (const double SY : { -1.0, 1.0 })
				{
					if (SY > 0.0)
					{
						continue;
					}
					Body(SX * (LawnW * 0.5 + (W * 0.5 - LawnW * 0.5) * 0.5), SY * (LawnD * 0.5 + (D * 0.5 - LawnD * 0.5) * 0.5), 0.0,
						(W * 0.5 - LawnW * 0.5) - 2.0, (D * 0.5 - LawnD * 0.5) - 2.0, BH * Rand(0.8, 1.0), 1.f);
				}
				Body(SX * (LawnW * 0.5 + (W * 0.5 - LawnW * 0.5) * 0.5), 0.0, 0.0, (W * 0.5 - LawnW * 0.5) - 2.0, LawnD - 2.0, BH * 0.7, 1.f);
			}
			Body(0.0, Back() - (D * 0.5 - LawnD * 0.5) * 0.5 - 0.5, 0.0, W - 2.0, (D * 0.5 - LawnD * 0.5) - 1.5, BH, 1.f);
			// Torre do relógio no meio do prédio do fundo.
			const double TowerY = Back() - (D * 0.5 - LawnD * 0.5) * 0.5 - 0.5;
			Solid(EShapeColor::Wall, 0.0, TowerY, 0.0, 4.0, 4.0, H);
			Solid(EShapeColor::Trim, 0.0, TowerY - 2.05, H - 3.0, 2.2, 0.1, 2.2);
			Solid(EShapeColor::Roof, 0.0, TowerY, H, 4.6, 4.6, 0.4);
			Solid(EShapeColor::Roof, 0.0, TowerY, H + 0.4, 2.0, 2.0, 2.5);
			// Árvores no gramado.
			for (const double SX : { -1.0, 1.0 })
			{
				for (const double SY : { -1.0, 1.0 })
				{
					Cylinder(EShapeColor::Wood, SX * LawnW * 0.25, SY * LawnD * 0.25, 0.0, 0.25, 2.2);
					Solid(EShapeColor::Crop, SX * LawnW * 0.25, SY * LawnD * 0.25, 2.0, 3.0, 3.0, 2.8);
				}
			}
		}

		/** Cemitério (M17): gramado murado, fileiras de túmulos, aleias e a capela. */
		void Cemetery()
		{
			Solid(EShapeColor::Crop, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.05);
			const double Wall = 0.3, WallH = 1.6;
			Solid(EShapeColor::Wall, 0.0, Back() - 0.35, 0.0, W - 0.6, Wall, WallH);
			for (const double Side : { -1.0, 1.0 })
			{
				Solid(EShapeColor::Wall, Side * (W * 0.5 - 0.35), 0.0, 0.0, Wall, D - 0.6, WallH);
				Solid(EShapeColor::Wall, Side * (W * 0.25 + 1.0), Front() + 0.35, 0.0, W * 0.5 - 2.6, Wall, WallH);
			}
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.06, 2.0, D - 1.0, 0.03);
			// Capela no fundo, no fim da aleia.
			Body(0.0, Back() - 3.5, 0.0, 4.0, 5.0, 4.5, 0.f);
			Solid(EShapeColor::Roof, 0.0, Back() - 3.5, 4.5, 4.4, 5.4, 0.5);
			Solid(EShapeColor::Trim, 0.0, Back() - 1.4, 5.0, 0.2, 0.2, 2.0);
			Solid(EShapeColor::Trim, 0.0, Back() - 1.4, 6.3, 1.0, 0.2, 0.2);
			// Túmulos em fileiras dos dois lados da aleia.
			for (double Y = Front() + 2.0; Y < Back() - 7.0; Y += 2.2)
			{
				for (const double Side : { -1.0, 1.0 })
				{
					for (double X = 2.0; X < W * 0.5 - 1.2; X += 1.6)
					{
						Solid(EShapeColor::Metal, Side * X, Y, 0.05, 0.9, 1.6, 0.25);
						Solid(EShapeColor::Trim, Side * X, Y + 0.7, 0.05, 0.8, 0.15, 0.8);
					}
				}
			}
		}

		/** Prefeitura (M18): bloco simétrico com escadaria, colunas, relógio no frontão e a torre com a bandeira. */
		void CityHall()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.06);
			const double BW = W - 2.0, BD = D * 0.6;
			const double BY = Back() - BD * 0.5 - 0.8;
			Body(0.0, BY, 0.0, BW, BD, H * 0.65, 1.f);
			Solid(EShapeColor::Trim, 0.0, BY, H * 0.65, BW + 0.4, BD + 0.4, 0.4);
			// Torre central com relógio e bandeira.
			Solid(EShapeColor::Wall, 0.0, BY, H * 0.65, 4.5, 4.5, H * 0.35);
			Solid(EShapeColor::Trim, 0.0, BY - 2.3, H * 0.85, 2.0, 0.1, 2.0);
			Solid(EShapeColor::Roof, 0.0, BY, H, 5.0, 5.0, 0.5);
			Solid(EShapeColor::Metal, 0.0, BY, H + 0.5, 0.12, 0.12, 4.0);
			Solid(EShapeColor::Accent, 0.6, BY, H + 3.6, 1.2, 0.05, 0.8);
			// Colunas e escadaria na frente.
			const double FrontY = BY - BD * 0.5 - 1.2;
			for (int32 c = 0; c < 4; ++c)
			{
				Cylinder(EShapeColor::Trim, -BW * 0.25 + BW * 0.5 * c / 3.0, FrontY, 0.6, 0.4, H * 0.5);
			}
			Solid(EShapeColor::Trim, 0.0, FrontY, H * 0.5 + 0.6, BW * 0.6, 2.0, 0.6);
			for (int32 Step = 0; Step < 3; ++Step)
			{
				Solid(EShapeColor::Pavement, 0.0, FrontY - 0.8 - Step * 0.6, 0.0, BW * 0.5, 0.6 + (2 - Step) * 1.2, 0.2 * (Step + 1));
			}
		}

		/** Banco (M18): prédio de vidro escuro com a faixa da marca e a porta giratória. */
		void Bank()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.06);
			const double BW = W - 1.6, BD = D - 2.6;
			const double BY = Back() - BD * 0.5 - 0.6;
			Body(0.0, BY, 0.0, BW, BD, 4.0, 0.f, EShapeColor::Trim);
			Solid(EShapeColor::Glass, 0.0, BY, 4.0, BW, BD, H - 4.0);
			Solid(EShapeColor::Accent, 0.0, BY - BD * 0.5 - 0.05, 3.2, BW, 0.1, 0.7);
			Cylinder(EShapeColor::Glass, 0.0, BY - BD * 0.5 - 0.6, 0.0, 2.0, 2.6);
			Solid(EShapeColor::Roof, 0.0, BY, H, BW + 0.2, BD + 0.2, 0.3);
		}

		/** Quartel (M18): muro em volta, pátio de formatura com mastro, alojamento comprido e a guarita. */
		void Barracks()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.06);
			for (const double Side : { -1.0, 1.0 })
			{
				Solid(EShapeColor::Wall, Side * (W * 0.5 - 0.35), 0.0, 0.0, 0.3, D - 0.6, 2.2);
				Solid(EShapeColor::Wall, Side * (W * 0.25 + 1.5), Front() + 0.35, 0.0, W * 0.5 - 3.6, 0.3, 2.2);
			}
			Solid(EShapeColor::Wall, 0.0, Back() - 0.35, 0.0, W - 0.6, 0.3, 2.2);
			// Alojamentos no fundo.
			for (const double Side : { -1.0, 1.0 })
			{
				Body(Side * W * 0.22, Back() - 4.5, 0.0, W * 0.38, 6.0, H, 1.f);
				Solid(EShapeColor::Roof, Side * W * 0.22, Back() - 4.5, H, W * 0.38 + 0.4, 6.4, 0.4);
			}
			// Pátio e mastro.
			Solid(EShapeColor::Crop, 0.0, 0.0, 0.07, W * 0.6, D * 0.35, 0.03);
			Solid(EShapeColor::Metal, 0.0, 0.0, 0.0, 0.15, 0.15, 10.0);
			Solid(EShapeColor::Accent, 0.6, 0.0, 8.8, 1.2, 0.05, 0.8);
			// Guarita no portão.
			Solid(EShapeColor::Wall, 2.6, Front() + 1.4, 0.0, 1.6, 1.6, 2.6);
			Solid(EShapeColor::Roof, 2.6, Front() + 1.4, 2.6, 2.0, 2.0, 0.2);
		}

		/** Praça: piso, chafariz no meio, bancos e canteiros. */
		void Square()
		{
			Solid(EShapeColor::Pavement, 0.0, 0.0, 0.0, W - 0.4, D - 0.4, 0.1);
			Add(EShapeKind::Cylinder, EShapeColor::Trim, 0.0, 0.0, 0.0, 4.0, 4.0, 0.6);
			Add(EShapeKind::Cylinder, EShapeColor::Glass, 0.0, 0.0, 0.0, 3.4, 3.4, 0.65);
			Cylinder(EShapeColor::Trim, 0.0, 0.0, 0.0, 0.5, 1.8);
			for (const double S : { -1.0, 1.0 })
			{
				Solid(EShapeColor::Crop, S * (W * 0.5 - 1.6), S * (D * 0.5 - 1.6), 0.0, 2.2, 2.2, 0.4);
				Solid(EShapeColor::Wood, S * (W * 0.3), -S * (D * 0.3), 0.0, 1.8, 0.5, 0.45);
			}
		}

		/** Arranha-céu (alta, nível 5; torre corporativa): pódio, torre em dois ou três degraus de vidro, coroa e antena. */
		void Skyscraper()
		{
			const double PodiumH = 2 * ShapeFloorM;
			const double PW = W - 0.8, PD = D - Rand(0.5, 2.0);
			const double PY = Front() + PD * 0.5;
			Body(0.0, PY, 0.0, PW, PD, PodiumH, 2.f);
			Parapet(0.0, PY, PodiumH, PW, PD, 0.9);
			const bool bGlass = Chance(0.75);
			const EShapeColor Skin = bGlass ? EShapeColor::Glass : EShapeColor::Wall;
			const float Windows = bGlass ? 2.f : 1.f;
			const double SpireH = Chance(0.6) ? Rand(10.0, 22.0) : 0.0;
			const double Top = FMath::Max(PodiumH + ShapeFloorM * 6.0, H - SpireH * 0.3);
			const int32 Tiers = RandInt(2, 3);
			double TW = FMath::Min(PW, PD) * Rand(0.62, 0.78), TD = TW * Rand(0.9, 1.15);
			const double TY = PY + Rand(-(PD - TD) * 0.2, (PD - TD) * 0.2);
			double Z = PodiumH;
			for (int32 Tier = 0; Tier < Tiers; ++Tier)
			{
				const double TierTop = Tier == Tiers - 1 ? Top : PodiumH + (Top - PodiumH) * (Tier + 1) / Tiers * Rand(0.92, 1.0);
				Body(0.0, TY, Z, TW, TD, TierTop - Z, Windows, Skin);
				// Frisos verticais nos cantos do degrau.
				for (const double SX : { -1.0, 1.0 })
				{
					Solid(EShapeColor::Trim, SX * (TW * 0.5 - 0.15), TY - TD * 0.5 + 0.15, Z, 0.3, 0.3, TierTop - Z);
				}
				Z = TierTop;
				TW *= Rand(0.72, 0.85);
				TD *= Rand(0.72, 0.85);
			}
			// Coroa: moldura e casa de máquinas; às vezes uma antena alta.
			Parapet(0.0, TY, Top, TW / Rand(0.72, 0.85), TD / Rand(0.72, 0.85), 1.6, 0.35);
			Solid(EShapeColor::Trim, 0.0, TY, Top, TW * 0.5, TD * 0.5, 3.0);
			if (SpireH > 0.0)
			{
				Solid(EShapeColor::Metal, 0.0, TY, Top + 3.0, 0.45, 0.45, SpireH);
			}
			// Marquise da entrada.
			Solid(EShapeColor::Accent, 0.0, PY - PD * 0.5 - 0.8, 3.0, PW * 0.4, 1.6, 0.25);
		}
	};

	const TArray<FString> ShapeStyles = {
		TEXT("caixa"), TEXT("casa"), TEXT("predio"), TEXT("torre"), TEXT("loja"), TEXT("mercado"), TEXT("escritorio"),
		TEXT("shopping"), TEXT("galpao"), TEXT("fabrica"), TEXT("fazenda"), TEXT("madeireira"), TEXT("mina"), TEXT("poco"), TEXT("publico"),
		TEXT("cabana"), TEXT("mansao"), TEXT("conjunto"), TEXT("arranha_ceu"),
		TEXT("usina"), TEXT("usina_carvao"), TEXT("solar"), TEXT("eolica"), TEXT("esgoto"), TEXT("hospital"), TEXT("aterro"), TEXT("parque"), TEXT("praca"),
		TEXT("posto"), TEXT("garagem"), TEXT("escola"), TEXT("faculdade"), TEXT("universidade"), TEXT("cemiterio"), TEXT("prefeitura"), TEXT("banco"), TEXT("quartel")
	};

	void HashInt(uint32& Hash, int64 Value)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			Hash = (Hash ^ static_cast<uint8>(Value >> (i * 8))) * 16777619u;
		}
	}
}

void FShapePiece::GetCorners(FVector OutCorners[8]) const
{
	const FQuat Quat = Rotation.Quaternion();
	int32 i = 0;
	for (const double SX : { -0.5, 0.5 })
	{
		for (const double SY : { -0.5, 0.5 })
		{
			for (const double SZ : { -0.5, 0.5 })
			{
				OutCorners[i++] = Center + Quat.RotateVector(FVector(SX * Size.X, SY * Size.Y, SZ * Size.Z));
			}
		}
	}
}

double FShapePiece::Bottom() const
{
	FVector Corners[8];
	GetCorners(Corners);
	double Min = Corners[0].Z;
	for (const FVector& C : Corners)
	{
		Min = FMath::Min(Min, C.Z);
	}
	return Min;
}

double FShapePiece::Top() const
{
	FVector Corners[8];
	GetCorners(Corners);
	double Max = Corners[0].Z;
	for (const FVector& C : Corners)
	{
		Max = FMath::Max(Max, C.Z);
	}
	return Max;
}

const TArray<FString>& FBuildingGrammar::Styles()
{
	return ShapeStyles;
}

bool FBuildingGrammar::IsStyle(const FString& Style)
{
	return ShapeStyles.Contains(Style);
}

void FBuildingGrammar::Generate(const FShapeInput& Input, TArray<FShapePiece>& Out)
{
	Out.Reset();
	FShaper S(Input, Out);
	const FString& Style = Input.Style;
	if (Style == TEXT("casa")) { S.House(); }
	else if (Style == TEXT("predio")) { S.Apartment(); }
	else if (Style == TEXT("torre")) { S.Tower(); }
	else if (Style == TEXT("loja")) { S.Shop(); }
	else if (Style == TEXT("mercado")) { S.Market(); }
	else if (Style == TEXT("escritorio")) { S.Office(); }
	else if (Style == TEXT("shopping")) { S.Mall(); }
	else if (Style == TEXT("galpao")) { S.Warehouse(); }
	else if (Style == TEXT("fabrica")) { S.Factory(); }
	else if (Style == TEXT("fazenda")) { S.Farm(); }
	else if (Style == TEXT("madeireira")) { S.Sawmill(); }
	else if (Style == TEXT("mina")) { S.Mine(); }
	else if (Style == TEXT("poco")) { S.OilWell(); }
	else if (Style == TEXT("publico")) { S.Civic(); }
	else if (Style == TEXT("cabana")) { S.Cabin(); }
	else if (Style == TEXT("mansao")) { S.Mansion(); }
	else if (Style == TEXT("conjunto")) { S.Housing(); }
	else if (Style == TEXT("arranha_ceu")) { S.Skyscraper(); }
	else if (Style == TEXT("usina")) { S.GasPlant(); }
	else if (Style == TEXT("usina_carvao")) { S.CoalPlant(); }
	else if (Style == TEXT("solar")) { S.SolarFarm(); }
	else if (Style == TEXT("eolica")) { S.WindFarm(); }
	else if (Style == TEXT("esgoto")) { S.Sewage(); }
	else if (Style == TEXT("hospital")) { S.Hospital(); }
	else if (Style == TEXT("aterro")) { S.Landfill(); }
	else if (Style == TEXT("parque")) { S.Park(); }
	else if (Style == TEXT("praca")) { S.Square(); }
	else if (Style == TEXT("posto")) { S.GasStation(); }
	else if (Style == TEXT("garagem")) { S.BusDepot(); }
	else if (Style == TEXT("escola")) { S.School(); }
	else if (Style == TEXT("faculdade")) { S.College(); }
	else if (Style == TEXT("universidade")) { S.University(); }
	else if (Style == TEXT("cemiterio")) { S.Cemetery(); }
	else if (Style == TEXT("prefeitura")) { S.CityHall(); }
	else if (Style == TEXT("banco")) { S.Bank(); }
	else if (Style == TEXT("quartel")) { S.Barracks(); }
	else { S.Box(); }
	if (S.In.bYard)
	{
		S.Dress(Style);
	}
}

uint32 FBuildingGrammar::Hash(const TArray<FShapePiece>& Pieces)
{
	uint32 Hash = 2166136261u;
	for (const FShapePiece& P : Pieces)
	{
		HashInt(Hash, static_cast<int64>(P.Kind) | (static_cast<int64>(P.Color) << 8));
		for (const FVector& V : { P.Center, P.Size, FVector(P.Rotation.Pitch, P.Rotation.Yaw, P.Rotation.Roll) })
		{
			HashInt(Hash, FMath::RoundToInt64(V.X * 1000.0));
			HashInt(Hash, FMath::RoundToInt64(V.Y * 1000.0));
			HashInt(Hash, FMath::RoundToInt64(V.Z * 1000.0));
		}
		HashInt(Hash, FMath::RoundToInt64(P.Windows * 1000.0));
		HashInt(Hash, FMath::RoundToInt64(P.Shade * 1000.0));
	}
	return Hash;
}

uint32 FBuildingGrammar::SeedFor(const FVector2D& CenterM, int32 TypeIndex)
{
	uint32 Hash = 2166136261u;
	HashInt(Hash, FMath::RoundToInt64(CenterM.X * 100.0));
	HashInt(Hash, FMath::RoundToInt64(CenterM.Y * 100.0));
	HashInt(Hash, TypeIndex);
	return Hash;
}
