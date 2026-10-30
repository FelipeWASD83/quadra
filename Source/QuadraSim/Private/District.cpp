#include "District.h"
#include "CitySimulation.h"
#include "RoadGeometry.h"
#include "Services.h"
#include "QuadraSimLog.h"
#include "QuadraText.h"
#include "Math/RandomStream.h"

#define LOCTEXT_NAMESPACE "Quadra.Bairro"

namespace
{
	/** Ponto do quadro do bairro (x ao longo, y de lado) no mundo. */
	FVector2D ToWorld(const FDistrictRequest& R, double X, double Y)
	{
		const double A = FMath::DegreesToRadians(R.AngleDeg);
		const double C = FMath::Cos(A);
		const double S = FMath::Sin(A);
		return R.Center + FVector2D(X * C - Y * S, X * S + Y * C);
	}

	void AddPiece(TArray<FDistrictPiece>& Out, const FDistrictRequest& R, const FVector2D& From, const FVector2D& To, bool bMain, const FVector2D* Control = nullptr)
	{
		FDistrictPiece Piece;
		Piece.Request.From = From;
		Piece.Request.To = To;
		Piece.Request.Type = bMain ? R.MainType : R.LocalType;
		if (Control)
		{
			Piece.Request.bCurved = true;
			Piece.Request.Control = *Control;
		}
		Piece.bMain = bMain;
		Out.Add(Piece);
	}

	/** Grade (ou quarteirões longos): linhas nos dois sentidos, de quarteirão a quarteirão; borda e cada terceira linha principais. */
	void GridLayout(TArray<FDistrictPiece>& Out, const FDistrictRequest& R, double StepX, double StepY, double Jitter, FRandomStream& Random)
	{
		const int32 Nx = FMath::Max(1, FMath::RoundToInt32(R.HalfSize.X * 2.0 / StepX));
		const int32 Ny = FMath::Max(1, FMath::RoundToInt32(R.HalfSize.Y * 2.0 / StepY));
		const double Dx = R.HalfSize.X * 2.0 / Nx;
		const double Dy = R.HalfSize.Y * 2.0 / Ny;
		// Pontos da grade; no orgânico os de dentro andam um pouco (a borda fica reta).
		TArray<FVector2D> Points;
		Points.SetNum((Nx + 1) * (Ny + 1));
		for (int32 j = 0; j <= Ny; ++j)
		{
			for (int32 i = 0; i <= Nx; ++i)
			{
				double X = -R.HalfSize.X + i * Dx;
				double Y = -R.HalfSize.Y + j * Dy;
				if (Jitter > 0.0 && i > 0 && i < Nx && j > 0 && j < Ny)
				{
					X += (Random.FRand() * 2.0 - 1.0) * Jitter * Dx;
					Y += (Random.FRand() * 2.0 - 1.0) * Jitter * Dy;
				}
				Points[j * (Nx + 1) + i] = ToWorld(R, X, Y);
			}
		}
		auto At = [&](int32 i, int32 j) { return Points[j * (Nx + 1) + i]; };
		auto Main = [](int32 Index, int32 Last) { return Index == 0 || Index == Last || Index % 3 == 0; };
		// Principais primeiro: as locais chegam nelas depois.
		for (const bool bWantMain : { true, false })
		{
			for (int32 j = 0; j <= Ny; ++j)
			{
				for (int32 i = 0; i < Nx; ++i)
				{
					if (Main(j, Ny) == bWantMain)
					{
						if (Jitter > 0.0 && !Main(j, Ny))
						{
							// Rua orgânica: uma curva leve entre os pontos.
							const FVector2D A = At(i, j), B = At(i + 1, j);
							const FVector2D Normal = FVector2D(-(B - A).Y, (B - A).X).GetSafeNormal();
							const FVector2D Control = (A + B) * 0.5 + Normal * (Random.FRand() * 2.0 - 1.0) * 0.12 * (B - A).Size();
							AddPiece(Out, R, A, B, false, &Control);
						}
						else
						{
							AddPiece(Out, R, At(i, j), At(i + 1, j), bWantMain);
						}
					}
				}
			}
			for (int32 i = 0; i <= Nx; ++i)
			{
				for (int32 j = 0; j < Ny; ++j)
				{
					if (Main(i, Nx) == bWantMain)
					{
						AddPiece(Out, R, At(i, j), At(i, j + 1), bWantMain);
					}
				}
			}
		}
	}

	/** Radial: raios principais saindo do centro e anéis locais em arco; o anel de fora é principal. */
	void RadialLayout(TArray<FDistrictPiece>& Out, const FDistrictRequest& R)
	{
		const double Radius = FMath::Min(R.HalfSize.X, R.HalfSize.Y);
		const int32 Rings = FMath::Max(1, FMath::FloorToInt32(Radius / R.BlockM));
		constexpr int32 Spokes = 8;
		auto Polar = [&](double Rad, int32 Spoke)
		{
			const double A = 2.0 * PI * Spoke / Spokes;
			return ToWorld(R, Rad * FMath::Cos(A), Rad * FMath::Sin(A));
		};
		const double Step = Radius / Rings;
		for (int32 s = 0; s < Spokes; ++s)
		{
			for (int32 k = 0; k < Rings; ++k)
			{
				AddPiece(Out, R, k == 0 ? R.Center : Polar(k * Step, s), Polar((k + 1) * Step, s), true);
			}
		}
		for (int32 k = 1; k <= Rings; ++k)
		{
			const double Rad = k * Step;
			for (int32 s = 0; s < Spokes; ++s)
			{
				// Arco entre dois raios: o controle da curva quadrática fica fora, na bissetriz.
				const double Mid = 2.0 * PI * (s + 0.5) / Spokes;
				const double Out2 = Rad / FMath::Cos(PI / Spokes);
				const FVector2D Control = ToWorld(R, Out2 * FMath::Cos(Mid), Out2 * FMath::Sin(Mid));
				AddPiece(Out, R, Polar(Rad, s), Polar(Rad, (s + 1) % Spokes), k == Rings, &Control);
			}
		}
	}

	/** Ruas sem saída: uma coletora principal no meio e ruas locais saindo dela para os dois lados, terminando antes da borda. */
	void CulDeSacLayout(TArray<FDistrictPiece>& Out, const FDistrictRequest& R)
	{
		const int32 N = FMath::Max(2, FMath::RoundToInt32(R.HalfSize.X * 2.0 / R.BlockM));
		const double Dx = R.HalfSize.X * 2.0 / N;
		for (int32 i = 0; i < N; ++i)
		{
			AddPiece(Out, R, ToWorld(R, -R.HalfSize.X + i * Dx, 0.0), ToWorld(R, -R.HalfSize.X + (i + 1) * Dx, 0.0), true);
		}
		const double Reach = FMath::Max(R.BlockM * 0.5, R.HalfSize.Y * 0.8);
		for (int32 i = 1; i < N; ++i)
		{
			const double X = -R.HalfSize.X + i * Dx;
			AddPiece(Out, R, ToWorld(R, X, 0.0), ToWorld(R, X, Reach), false);
			AddPiece(Out, R, ToWorld(R, X, 0.0), ToWorld(R, X, -Reach), false);
		}
	}

	/** Trechos de agora que vieram dos pedaços do bairro (o meio do trecho em cima de um pedaço do mesmo tipo). */
	TArray<FRoadEdgeId> EdgesOf(const FRoadGraph& Roads, const TArray<FDistrictPiece>& Pieces)
	{
		TArray<FRoadEdgeId> Found;
		Roads.ForEachEdge([&](FRoadEdgeId Id, const FRoadEdge& Edge)
		{
			const FVector2D Mid = RoadGeometry::PointAt(Edge.Points, Edge.Length * 0.5).Point;
			for (const FDistrictPiece& Piece : Pieces)
			{
				if (Piece.Request.Type == Edge.Type && Piece.Plan.Points.Num() >= 2 && RoadGeometry::Closest(Piece.Plan.Points, Mid).Distance < 1.5)
				{
					Found.Add(Id);
					return;
				}
			}
		});
		return Found;
	}
}

const TCHAR* DistrictLayoutId(EDistrictLayout Layout)
{
	static const TCHAR* Ids[DistrictLayoutCount] = { TEXT("grade"), TEXT("quarteiroes_longos"), TEXT("radial"), TEXT("organico"), TEXT("sem_saida") };
	return Layout < EDistrictLayout::Count ? Ids[static_cast<int32>(Layout)] : TEXT("");
}

int32 FindDistrictLayout(const FString& Id)
{
	for (int32 i = 0; i < DistrictLayoutCount; ++i)
	{
		if (Id == DistrictLayoutId(static_cast<EDistrictLayout>(i)))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

TArray<FDistrictPiece> FDistrictGenerator::Generate(const FDistrictRequest& Request)
{
	TArray<FDistrictPiece> Out;
	FDistrictRequest R = Request;
	R.BlockM = FMath::Clamp(R.BlockM, 40.0, 400.0);
	R.HalfSize = FVector2D(FMath::Clamp(R.HalfSize.X, R.BlockM * 0.5, 1000.0), FMath::Clamp(R.HalfSize.Y, R.BlockM * 0.5, 1000.0));
	FRandomStream Random(R.Seed);
	switch (R.Layout)
	{
	case EDistrictLayout::Grid: GridLayout(Out, R, R.BlockM, R.BlockM, 0.0, Random); break;
	case EDistrictLayout::LongBlocks: GridLayout(Out, R, R.BlockM * 2.0, R.BlockM, 0.0, Random); break;
	case EDistrictLayout::Organic: GridLayout(Out, R, R.BlockM, R.BlockM, 0.22, Random); break;
	case EDistrictLayout::Radial: RadialLayout(Out, R); break;
	case EDistrictLayout::CulDeSac: CulDeSacLayout(Out, R); break;
	default: break;
	}
	return Out;
}

FDistrictPlan FDistrictGenerator::Plan(const FCitySimulation& Sim, const FDistrictRequest& Request)
{
	FDistrictPlan Result;
	Result.Pieces = Generate(Request);
	for (FDistrictPiece& Piece : Result.Pieces)
	{
		Piece.Plan = FRoadPlanner::Plan(Sim.GetRoads(), Sim.GetData(), Piece.Request, &Sim.GetTerrain(), &Sim.GetPlots());
		if (Piece.Plan.bOk)
		{
			Result.Cost += Piece.Plan.Cost;
			++Result.Accepted;
		}
	}
	return Result;
}

FString FCmdBuildDistrict::Describe() const
{
	return FString::Printf(TEXT("bairro %s de %.0f x %.0f m em (%.0f, %.0f), quarteirão de %.0f m"), DistrictLayoutId(Request.Layout),
		Request.HalfSize.X * 2.0, Request.HalfSize.Y * 2.0, Request.Center.X, Request.Center.Y, Request.BlockM);
}

FCommandResult FCmdBuildDistrict::Validate(const FCitySimulation& Sim) const
{
	const FCityData& Data = Sim.GetData();
	for (const int32 Type : { Request.MainType, Request.LocalType })
	{
		if (!Data.Roads.Types.IsValidIndex(Type) || !Data.Roads.Types[Type].bPlayerBuildable)
		{
			return FCommandResult::Fail(LOCTEXT("TipoInvalido", "tipo de via que a cidade não constrói"));
		}
		if (!Sim.GetProgression().IsRoadUnlocked(Data, Type))
		{
			return FCommandResult::Fail(FText::Format(LOCTEXT("TipoBloqueado", "{0}: {1}"), QuadraText::Name(TEXT("estradas"), Data.Roads.Types[Type].Id, Data.Roads.Types[Type].Name),
				FProgression::LockedReason(Data, Data.Progression.RoadMilestone[Type])));
		}
	}
	const FDistrictPlan Plan = FDistrictGenerator::Plan(Sim, Request);
	if (Plan.Accepted == 0)
	{
		const FDistrictPiece* Failed = Plan.Pieces.FindByPredicate([](const FDistrictPiece& P) { return !P.Plan.bOk; });
		return FCommandResult::Fail(Failed ? FText::Format(LOCTEXT("NadaCabe", "nenhuma rua cabe aqui ({0})"), Failed->Plan.Reason) : LOCTEXT("NadaCabeVazio", "nenhuma rua cabe aqui"));
	}
	return FCommandResult::Ok(Plan.Cost);
}

void FCmdBuildDistrict::Apply(FCitySimulation& Sim) const
{
	// A prévia planejou cada pedaço sozinho; aqui eles entram um depois do outro (cada um já vê os de antes).
	const FDistrictPlan Preview = FDistrictGenerator::Plan(Sim, Request);
	TArray<FDistrictPiece> Built;
	int64 Spent = 0;
	for (const FDistrictPiece& Piece : Preview.Pieces)
	{
		if (!Piece.Plan.bOk)
		{
			continue;
		}
		FDistrictPiece Now = Piece;
		Now.Plan = FRoadPlanner::Plan(Sim.GetRoads(), Sim.GetData(), Piece.Request, &Sim.GetTerrain(), &Sim.GetPlots());
		if (!Now.Plan.bOk)
		{
			continue;
		}
		FRoadPlanner::Apply(Sim.GetRoadsMutable(), Sim.GetData(), Now.Plan);
		Spent += Now.Plan.Cost;
		Built.Add(Now);
	}
	// O caixa pagou a prévia: acerta a diferença do que entrou de verdade.
	Sim.AddMoney(Preview.Cost - Spent);
	FCitySimulation::FDistrictRecord Record;
	Record.Pieces = Built;
	Record.Paid = Spent;
	Record.bValid = Built.Num() > 0;
	Sim.SetLastDistrict(MoveTemp(Record));
	UE_LOG(LogRoads, Log, TEXT("Bairro: %d de %d pedaço(s), %lld"), Built.Num(), Preview.Pieces.Num(), Spent);
	if (Request.bZone && Built.Num() > 0)
	{
		// As faixas de zona das ruas novas aparecem depois deste comando; o zoneamento vai na próxima fronteira.
		Sim.Enqueue(MakeUnique<FCmdZoneDistrict>(Built));
	}
}

FCommandResult FCmdUndoDistrict::Validate(const FCitySimulation& Sim) const
{
	const FCitySimulation::FDistrictRecord& Record = Sim.GetLastDistrict();
	if (!Record.bValid)
	{
		return FCommandResult::Fail(LOCTEXT("NadaDesfazer", "não há bairro para desfazer"));
	}
	const TArray<FRoadEdgeId> Edges = EdgesOf(Sim.GetRoads(), Record.Pieces);
	bool bBuilt = false;
	Sim.GetBuildings().ForEach([&](int32, const FBuilding& Building)
	{
		const FRoadEdgeId Access = FCityServices::AccessEdgeOf(Building, Sim.GetZones());
		bBuilt |= Access.IsSet() && Edges.Contains(Access);
	});
	if (bBuilt)
	{
		return FCommandResult::Fail(LOCTEXT("JaTemPredio", "já tem prédio no bairro: demolir rua por rua"));
	}
	return FCommandResult::Ok(-Record.Paid);
}

void FCmdUndoDistrict::Apply(FCitySimulation& Sim) const
{
	const TArray<FDistrictPiece> Pieces = Sim.GetLastDistrict().Pieces;
	// Tirar um trecho pode fundir dois vizinhos (o id muda): procura de novo até não sobrar nenhum.
	for (int32 Pass = 0; Pass < 8; ++Pass)
	{
		const TArray<FRoadEdgeId> Edges = EdgesOf(Sim.GetRoads(), Pieces);
		if (Edges.Num() == 0)
		{
			break;
		}
		for (const FRoadEdgeId Edge : Edges)
		{
			Sim.GetRoadsMutable().RemoveEdge(Edge);
		}
	}
	Sim.SetLastDistrict(FCitySimulation::FDistrictRecord());
}

void FCmdZoneDistrict::Apply(FCitySimulation& Sim) const
{
	const FCityData& Data = Sim.GetData();
	const int32 Housing = Data.Zones.Types.IndexOfByPredicate([](const FZoneType& Z) { return Z.Role == EZoneRole::Housing; });
	const int32 Commerce = Data.Zones.Types.IndexOfByPredicate([](const FZoneType& Z) { return Z.Role == EZoneRole::Commerce; });
	const FRoadGraph& Roads = Sim.GetRoads();
	TMap<int32, int32> ZoneOfEdge;
	Roads.ForEachEdge([&](FRoadEdgeId Id, const FRoadEdge& Edge)
	{
		const FVector2D Mid = RoadGeometry::PointAt(Edge.Points, Edge.Length * 0.5).Point;
		for (const FDistrictPiece& Piece : Pieces)
		{
			if (Piece.Request.Type == Edge.Type && Piece.Plan.Points.Num() >= 2 && RoadGeometry::Closest(Piece.Plan.Points, Mid).Distance < 1.5)
			{
				ZoneOfEdge.Add(Id.Index, Piece.bMain ? Commerce : Housing);
				return;
			}
		}
	});
	FZoneGrid& Zones = Sim.GetZonesMutable();
	TArray<TPair<int32, int32>> Changes;
	Zones.ForEachCell([&](int32 Index, const FZoneCell& Cell)
	{
		const int32* Zone = Cell.Edge.IsSet() ? ZoneOfEdge.Find(Cell.Edge.Index) : nullptr;
		if (Zone && *Zone != INDEX_NONE && Cell.Zone == INDEX_NONE && Cell.Building == INDEX_NONE)
		{
			Changes.Add({ Index, *Zone });
		}
	});
	for (const TPair<int32, int32>& Change : Changes)
	{
		Zones.SetZone(Change.Key, Change.Value);
	}
	UE_LOG(LogZoning, Log, TEXT("Bairro zoneado: %d célula(s)"), Changes.Num());
}

FCommandResult FCmdFlipOneway::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetRoads().IsAlive(Edge))
	{
		return FCommandResult::Fail(LOCTEXT("TrechoSumiu", "o trecho não existe mais"));
	}
	if (Sim.GetRoads().GetEdge(Edge).Oneway == ERoadOneway::Both)
	{
		return FCommandResult::Fail(LOCTEXT("SoMaoUnica", "só via de mão única tem sentido para inverter"));
	}
	return FCommandResult::Ok();
}

void FCmdFlipOneway::Apply(FCitySimulation& Sim) const
{
	const ERoadOneway Now = Sim.GetRoads().GetEdge(Edge).Oneway;
	Sim.GetRoadsMutable().SetOneway(Edge, Now == ERoadOneway::AtoB ? ERoadOneway::BtoA : ERoadOneway::AtoB);
}

int64 FCmdSetNodeControl::CostOf(const FCitySimulation& Sim, ENodeControl Control)
{
	const FTrafficConfig& T = Sim.GetData().Traffic;
	double Cost = 0.0;
	switch (Control)
	{
	case ENodeControl::Signal: Cost = T.SignalCost; break;
	case ENodeControl::Stop: Cost = T.StopCost; break;
	case ENodeControl::Yield: Cost = T.YieldCost; break;
	case ENodeControl::RoundaboutS: Cost = T.RoundaboutCost[0]; break;
	case ENodeControl::RoundaboutM: Cost = T.RoundaboutCost[1]; break;
	case ENodeControl::RoundaboutL: Cost = T.RoundaboutCost[2]; break;
	default: break;
	}
	return FMath::RoundToInt64(Cost);
}

FCommandResult FCmdSetNodeControl::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetRoads().IsAlive(Node))
	{
		return FCommandResult::Fail(LOCTEXT("CruzamentoSumiu", "o cruzamento não existe mais"));
	}
	if (Control != ENodeControl::Auto && Control != ENodeControl::None && Sim.GetRoads().GetNode(Node).Edges.Num() < 3)
	{
		return FCommandResult::Fail(LOCTEXT("PrecisaCruzamento", "precisa de um cruzamento de três vias ou mais"));
	}
	if (Sim.GetRoads().GetNode(Node).Control == Control)
	{
		return FCommandResult::Fail(LOCTEXT("JaEsse", "o cruzamento já tem esse controle"));
	}
	return FCommandResult::Ok(CostOf(Sim, Control));
}

void FCmdSetNodeControl::Apply(FCitySimulation& Sim) const
{
	Sim.GetRoadsMutable().SetControl(Node, Control);
}

FCommandResult FCmdSetSignalTiming::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetRoads().IsAlive(Node))
	{
		return FCommandResult::Fail(LOCTEXT("CruzamentoSumiu", "o cruzamento não existe mais"));
	}
	if (FTrafficSystem::EffectiveControl(Sim.GetRoads(), Sim.GetData(), Node) != ENodeControl::Signal)
	{
		return FCommandResult::Fail(LOCTEXT("SemSinal", "o cruzamento não tem sinal"));
	}
	const FTrafficConfig& T = Sim.GetData().Traffic;
	if (CycleS != 0.f && (CycleS < T.SignalCycleMinS || CycleS > T.SignalCycleMaxS))
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("CicloFora", "o ciclo vai de {0} a {1} s (0 volta ao automático)"),
			FText::AsNumber(FMath::RoundToInt32(T.SignalCycleMinS)), FText::AsNumber(FMath::RoundToInt32(T.SignalCycleMaxS))));
	}
	if (Split != 0.f && (Split < 0.25f || Split > 0.75f))
	{
		return FCommandResult::Fail(LOCTEXT("DivisaoFora", "a divisão do verde vai de 0,25 a 0,75 (0 volta ao automático)"));
	}
	return FCommandResult::Ok(FMath::RoundToInt64(T.SignalTimingCost));
}

void FCmdSetSignalTiming::Apply(FCitySimulation& Sim) const
{
	Sim.GetRoadsMutable().SetSignalTiming(Node, CycleS, Split);
}

FCommandResult FCmdToggleCrossing::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetRoads().IsAlive(Edge))
	{
		return FCommandResult::Fail(LOCTEXT("TrechoSumiu", "o trecho não existe mais"));
	}
	const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
	if (Sim.GetData().Roads.Types.IsValidIndex(E.Type) && !Sim.GetData().Roads.Types[E.Type].bSidewalk)
	{
		return FCommandResult::Fail(LOCTEXT("SemCalcada", "via sem calçada não tem faixa de pedestres"));
	}
	// Pôr custa, tirar não.
	const bool bAtA = AlongA < NodeReachM;
	const bool bAtB = AlongA > E.Length - NodeReachM;
	bool bExists = false;
	if (bAtA || bAtB)
	{
		bExists = bAtA ? E.bCrossA : E.bCrossB;
	}
	else
	{
		bExists = E.MidCrossings.ContainsByPredicate([this](double Along) { return FMath::Abs(Along - AlongA) < 10.0; });
	}
	return FCommandResult::Ok(bExists ? 0 : FMath::RoundToInt64(Sim.GetData().Traffic.CrossingCost));
}

void FCmdToggleCrossing::Apply(FCitySimulation& Sim) const
{
	const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
	if (AlongA < NodeReachM || AlongA > E.Length - NodeReachM)
	{
		const bool bAtA = AlongA < NodeReachM;
		Sim.GetRoadsMutable().SetCrossingAtEnd(Edge, bAtA, !(bAtA ? E.bCrossA : E.bCrossB));
	}
	else
	{
		Sim.GetRoadsMutable().ToggleMidCrossing(Edge, AlongA, 10.0);
	}
}

#undef LOCTEXT_NAMESPACE
