#include "Robot.h"

#include "BankCommands.h"
#include "CitySave.h"
#include "CitySimulation.h"
#include "Economy.h"
#include "EconomyCommands.h"
#include "Education.h"
#include "LandCommands.h"
#include "LandPlots.h"
#include "LandValue.h"
#include "Politics.h"
#include "PoliticsCommands.h"
#include "Progression.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "Services.h"
#include "Trade.h"
#include "Traffic.h"
#include "Transit.h"
#include "TransitCommands.h"
#include "WorldOptions.h"
#include "ZoneCommands.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	/** Serviços de alcance que o robô acompanha, com o prédio que ele põe para cada um. */
	struct FRobotService
	{
		EServiceKind Kind;
		const TCHAR* Building;
		const TCHAR* Column;
	};
	const FRobotService RobotServices[] = {
		{ EServiceKind::Police, TEXT("delegacia"), TEXT("policia") },
		{ EServiceKind::Fire, TEXT("bombeiros"), TEXT("bombeiro") },
		{ EServiceKind::Health, TEXT("posto_saude"), TEXT("saude") },
		{ EServiceKind::Garbage, TEXT("coleta_lixo"), TEXT("lixo") },
		{ EServiceKind::Leisure, TEXT("parque"), TEXT("lazer") },
		{ EServiceKind::Post, TEXT("correios"), TEXT("correio") },
		{ EServiceKind::Library, TEXT("biblioteca"), TEXT("biblioteca") },
	};
	const TCHAR* SchoolByStage[] = { TEXT("escola_fundamental"), TEXT("escola_media"), TEXT("faculdade"), TEXT("universidade") };

	/** Distância do lado da rua em que se procura lugar para prédio público (cai na célula da frente). */
	constexpr double FrontOffsetM = 6.0;
	/** Passo entre os lugares candidatos ao longo da rua. */
	constexpr double CandidateStepM = 16.0;
	/**
	 * O robô não deixa o caixa (fora do sandbox) cair abaixo de um mês de despesa para construir, entre mil
	 * (a vila do começo precisa crescer, mesmo no vermelho) e 15 mil.
	 */
	int64 ReserveOf(const FCitySimulation& Sim)
	{
		return FMath::Clamp<int64>(Sim.GetEconomy().GetProjection().Expenses(), 1000, 15000);
	}

	/** Fração dos prédios de zona vivos com o serviço. */
	double CoverageOf(const FCitySimulation& Sim, EServiceKind Kind)
	{
		int32 Total = 0;
		int32 Covered = 0;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (!B.IsPublic() && !B.bAbandoned)
			{
				++Total;
				Covered += B.HasCoverage(static_cast<int32>(Kind)) ? 1 : 0;
			}
		});
		return Total > 0 ? static_cast<double>(Covered) / Total : 1.0;
	}

	/** Conta avisos e erros do log enquanto a partida do robô roda (e guarda os primeiros textos). */
	class FRobotLogCounter final : public FOutputDevice
	{
	public:
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			const ELogVerbosity::Type Level = static_cast<ELogVerbosity::Type>(Verbosity & ELogVerbosity::VerbosityMask);
			if (Level != ELogVerbosity::Warning && Level != ELogVerbosity::Error && Level != ELogVerbosity::Fatal)
			{
				return;
			}
			FScopeLock Lock(&Guard);
			(Level == ELogVerbosity::Warning ? Warnings : Errors)++;
			if (First.Num() < 12)
			{
				const FString Text = FString::Printf(TEXT("%s %s: %s"), Level == ELogVerbosity::Warning ? TEXT("aviso") : TEXT("erro"), *Category.ToString(), V);
				First.AddUnique(Text.Left(240));
			}
		}
		virtual bool CanBeUsedOnAnyThread() const override { return true; }

		FCriticalSection Guard;
		int32 Warnings = 0;
		int32 Errors = 0;
		TArray<FString> First;
	};
}

TArray<FRobotScenario> FRobotScenario::All()
{
	TArray<FRobotScenario> Out;
	auto Add = [&Out](const TCHAR* Id, const TCHAR* Difficulty, bool bSandbox, int32 Years, int32 MaxRing)
	{
		FRobotScenario S;
		S.Id = Id;
		S.Difficulty = Difficulty;
		S.bSandbox = bSandbox;
		S.Years = Years;
		S.MaxRing = MaxRing;
		Out.Add(S);
	};
	Add(TEXT("pequena-normal"), TEXT("normal"), false, 3, 3);
	Add(TEXT("media-normal"), TEXT("normal"), false, 6, 6);
	Add(TEXT("media-facil"), TEXT("facil"), false, 6, 6);
	Add(TEXT("media-dificil"), TEXT("dificil"), false, 6, 6);
	Add(TEXT("grande-normal"), TEXT("normal"), false, 10, 14);
	Add(TEXT("grande-sandbox"), TEXT("normal"), true, 6, 14);
	return Out;
}

FQuadraRobot::FQuadraRobot(FCitySimulation& InSim)
	: Sim(InSim)
{
	Home = Sim.GetHomeCenter();
	RoadType = FMath::Max(0, Sim.GetData().Roads.FindType(TEXT("rua")));
}

bool FQuadraRobot::Run(TUniquePtr<FCityCommand> Command)
{
	const int64 Before = Sim.GetAppliedCount();
	Sim.Enqueue(MoveTemp(Command));
	Sim.ApplyPendingCommands();
	const bool bOk = Sim.GetAppliedCount() > Before;
	(bOk ? CommandsOk : CommandsRejected)++;
	return bOk;
}

bool FQuadraRobot::IsOwnedSegment(const FVector2D& A, const FVector2D& B) const
{
	const FLandPlots& Plots = Sim.GetPlots();
	if (Plots.Num() <= 1)
	{
		return true;
	}
	for (int32 i = 0; i <= 4; ++i)
	{
		if (!Plots.IsOwnedAt(FMath::Lerp(A, B, i / 4.0)))
		{
			return false;
		}
	}
	return true;
}

void FQuadraRobot::BuildRing(int32 NewRing)
{
	// Os pedaços novos: cada linha da grade vai de -R a R; o anel novo soma as quatro linhas de fora inteiras e
	// estica as de dentro um quarteirão de cada lado. Pedaço de um quarteirão: o grafo já tem nó em cada esquina.
	// Vão para a fila, do mais perto do centro para o mais longe, e saem conforme o caixa deixa (BuildPending).
	const int32 R = NewRing;
	TArray<FIntVector4> Pieces;
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		for (int32 Line = -R; Line <= R; ++Line)
		{
			for (int32 k = -R; k < R; ++k)
			{
				const bool bNew = FMath::Abs(Line) == R || k == -R || k == R - 1;
				if (bNew)
				{
					Pieces.Add(Axis == 0 ? FIntVector4(k, Line, k + 1, Line) : FIntVector4(Line, k, Line, k + 1));
				}
			}
		}
	}
	Pieces.Sort([](const FIntVector4& A, const FIntVector4& B)
	{
		auto Reach = [](const FIntVector4& P) { return FMath::Abs(P.X + P.Z) + FMath::Abs(P.Y + P.W); };
		return Reach(A) < Reach(B);
	});
	Pending.Append(Pieces);
	Ring = NewRing;
}

void FQuadraRobot::BuildPending()
{
	const bool bFree = Sim.GetOptions().Sandbox.InfiniteMoney();
	const double PieceCost = Block * Sim.GetData().Roads.Types[RoadType].CostPerM;
	while (Pending.Num() > 0 && (bFree || Sim.GetMoney() > PieceCost + ReserveOf(Sim)))
	{
		const FIntVector4 P = Pending[0];
		Pending.RemoveAt(0);
		Built.Add(P);
		const FVector2D A = Grid(P.X, P.Y);
		const FVector2D B = Grid(P.Z, P.W);
		if (!IsOwnedSegment(A, B))
		{
			continue;
		}
		FRoadRequest Request;
		Request.From = A;
		Request.To = B;
		Request.Type = RoadType;
		Run(MakeUnique<FCmdBuildRoad>(Request));
	}
}

int32 FQuadraRobot::PickZone(const FVector2D& BlockCenter)
{
	const FCityData& Data = Sim.GetData();
	const int32 Res = Data.Zones.FindType(TEXT("residencial"));
	const int32 Com = Data.Zones.FindType(TEXT("comercial"));
	const int32 Ind = Data.Zones.FindType(TEXT("industrial"));
	const int32 Off = Data.Zones.FindType(TEXT("escritorio"));
	const FEconomy& E = Sim.GetEconomy();
	// A indústria fica numa cunha a leste, longe de onde se mora (a poluição e o ruído ficam de um lado só).
	const FVector2D Rel = BlockCenter - Home;
	const double Angle = FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Rel.Y, Rel.X)));
	if (Ind != INDEX_NONE && Angle < 35.0 && E.GetDemand(Ind) > -0.5)
	{
		return Ind;
	}
	struct FOption { int32 Zone; double Weight; };
	TArray<FOption> Options;
	if (Res != INDEX_NONE) { Options.Add({ Res, 0.62 }); }
	if (Com != INDEX_NONE) { Options.Add({ Com, 0.2 }); }
	if (Off != INDEX_NONE && Sim.IsUnlocked(EUnlockKind::Zone, Off)) { Options.Add({ Off, 0.18 }); }
	if (Ind != INDEX_NONE && E.GetDemand(Ind) > 0.5) { Options.Add({ Ind, 0.15 }); }
	double Sum = 0.0;
	for (FOption& O : Options)
	{
		O.Weight *= FMath::Max(0.05, 1.0 + E.GetDemand(O.Zone));
		Sum += O.Weight;
	}
	double Pick = Rng.FRand() * Sum;
	for (const FOption& O : Options)
	{
		Pick -= O.Weight;
		if (Pick <= 0.0)
		{
			return O.Zone;
		}
	}
	return Options.Num() > 0 ? Options.Last().Zone : 0;
}

void FQuadraRobot::ZoneReady()
{
	// Quarteirão com as quatro ruas feitas ganha zona (uma vez só).
	const int32 R = Ring;
	for (int32 By = -R; By < R; ++By)
	{
		for (int32 Bx = -R; Bx < R; ++Bx)
		{
			if (Painted.Contains(FIntPoint(Bx, By)) || !Built.Contains(FIntVector4(Bx, By, Bx + 1, By)) || !Built.Contains(FIntVector4(Bx, By + 1, Bx + 1, By + 1))
				|| !Built.Contains(FIntVector4(Bx, By, Bx, By + 1)) || !Built.Contains(FIntVector4(Bx + 1, By, Bx + 1, By + 1)))
			{
				continue;
			}
			Painted.Add(FIntPoint(Bx, By));
			const FVector2D Min = Grid(Bx, By);
			const FVector2D Max = Grid(Bx + 1, By + 1);
			if (!IsOwnedSegment(Min, Max) || !IsOwnedSegment(FVector2D(Min.X, Max.Y), FVector2D(Max.X, Min.Y)))
			{
				continue;
			}
			// O primeiro anel tem quatro quarteirões: dois de moradia, um de comércio e um de indústria.
			int32 Zone = PickZone((Min + Max) * 0.5);
			if (FMath::Max(FMath::Abs(Bx * 2 + 1), FMath::Abs(By * 2 + 1)) == 1)
			{
				const FCityData& Data = Sim.GetData();
				const int32 Index = (Bx + 1) + (By + 1) * 2;
				const TCHAR* Ids[] = { TEXT("residencial"), TEXT("industrial"), TEXT("residencial"), TEXT("comercial") };
				Zone = FMath::Max(0, Data.Zones.FindType(Ids[Index]));
			}
			Run(MakeUnique<FCmdPaintZone>(FBox2D(Min, Max), Zone));
		}
	}
}

bool FQuadraRobot::BuyPlotsFor(int32 NewRing)
{
	const FLandPlots& Plots = Sim.GetPlots();
	if (Plots.Num() <= 1)
	{
		return true;
	}
	const double Half = NewRing * Block;
	TArray<int32> Needed;
	for (double X = -Half; X <= Half + 1.0; X += Block)
	{
		for (double Y = -Half; Y <= Half + 1.0; Y += Block)
		{
			const int32 Plot = Plots.PlotAt(Home + FVector2D(X, Y));
			if (Plot != INDEX_NONE && !Plots.IsOwned(Plot))
			{
				Needed.AddUnique(Plot);
			}
		}
	}
	for (const int32 Plot : Needed)
	{
		if (Plots.IsOwned(Plot) || Plots.NumOwned() >= Sim.GetPlotsAllowed())
		{
			continue;
		}
		const FCommandResult Check = Sim.Preview(FCmdBuyPlot(Plot));
		if (Check.bOk && (Sim.GetOptions().Sandbox.InfiniteMoney() || Sim.GetMoney() - Check.Cost > ReserveOf(Sim) * 4))
		{
			Run(MakeUnique<FCmdBuyPlot>(Plot));
		}
	}
	for (const int32 Plot : Needed)
	{
		if (!Plots.IsOwned(Plot))
		{
			return false;
		}
	}
	return true;
}

TArray<FVector2D> FQuadraRobot::Candidates() const
{
	// Os dois lados de cada rua da grade, a 6 m do eixo, longe das esquinas; inclui o lado de fora do último anel.
	TArray<FVector2D> Out;
	const int32 R = Ring;
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		for (int32 Line = -R; Line <= R; ++Line)
		{
			for (double Along = -R * Block + 16.0; Along <= R * Block - 16.0; Along += CandidateStepM)
			{
				if (FMath::Abs(FMath::Fmod(Along + 1000.0 * Block, Block)) < 15.0 || FMath::Abs(FMath::Fmod(Along + 1000.0 * Block, Block)) > Block - 15.0)
				{
					continue;
				}
				for (const double Side : { -FrontOffsetM, FrontOffsetM })
				{
					const FVector2D Local = Axis == 0 ? FVector2D(Along, Line * Block + Side) : FVector2D(Line * Block + Side, Along);
					const FVector2D Point = Home + Local;
					if (Sim.GetPlots().Num() <= 1 || Sim.GetPlots().IsOwnedAt(Point))
					{
						Out.Add(Point);
					}
				}
			}
		}
	}
	return Out;
}

bool FQuadraRobot::CanAfford(int32 Type) const
{
	const FCityData& Data = Sim.GetData();
	if (Sim.GetOptions().Sandbox.InfiniteMoney())
	{
		return true;
	}
	// Paga o prédio e aguenta a manutenção dele: o saldo do mês previsto, já com ela, fica com uma sobra de 10% da
	// receita (sem sobra a cidade não abre rua e para de crescer, como no Difícil do ciclo 4), ou o caixa paga dois anos.
	const FPublicBuildingType& T = Data.Services.Types[Type];
	const int64 After = Sim.GetMoney() - T.Cost;
	const FMonthReport& Projection = Sim.GetEconomy().GetProjection();
	const double Balance = Projection.Balance() - T.UpkeepPerMonth;
	const int64 Reserve = ReserveOf(Sim);
	return After > Reserve && (Balance >= Projection.Income() * 0.1 || After - FMath::Max(0.0, -Balance) * 24.0 > Reserve);
}

bool FQuadraRobot::Place(int32 Type, TFunctionRef<double(const FVector2D&)> Score, bool bEssential)
{
	const FCityData& Data = Sim.GetData();
	if (!Data.Services.Types.IsValidIndex(Type) || !Sim.IsUnlocked(EUnlockKind::Public, Type))
	{
		return false;
	}
	if (bEssential ? !Sim.GetOptions().Sandbox.InfiniteMoney() && Sim.GetMoney() < Data.Services.Types[Type].Cost : !CanAfford(Type))
	{
		return false;
	}
	TArray<TPair<double, FVector2D>> Scored;
	for (const FVector2D& Point : Candidates())
	{
		const double S = Score(Point);
		if (S >= 0.0)
		{
			Scored.Emplace(S, Point);
		}
	}
	Scored.Sort([](const TPair<double, FVector2D>& A, const TPair<double, FVector2D>& B) { return A.Key > B.Key; });
	// Os 160 melhores; se nenhum couber (o miolo já está construído, e prédio grande não acha lugar), todos os
	// outros, de fora para dentro: a borda da cidade é onde ainda sobra lote vazio. (Só o lado de fora do último
	// anel não basta: com a expansão parada para juntar dinheiro, as ruas dele ainda não existem.)
	if (Scored.Num() > 160)
	{
		TArray<TPair<double, FVector2D>> Rest(Scored.GetData() + 160, Scored.Num() - 160);
		Rest.Sort([this](const TPair<double, FVector2D>& A, const TPair<double, FVector2D>& B)
		{
			return FVector2D::DistSquared(A.Value, Home) > FVector2D::DistSquared(B.Value, Home);
		});
		Scored.SetNum(160);
		Scored.Append(Rest);
	}
	// Por que não coube (o motivo que mais apareceu), para o resumo: prédio que nunca acha lugar é achado do ciclo.
	TMap<FString, int32> Reasons;
	for (const TPair<double, FVector2D>& Item : Scored)
	{
		FText Reason;
		if (FCmdPlacePublicBuilding::FootprintAt(Sim, Item.Value, Type, Reason).Num() == 0)
		{
			Reasons.FindOrAdd(Reason.ToString())++;
			continue;
		}
		if (Run(MakeUnique<FCmdPlacePublicBuilding>(Item.Value, Type)))
		{
			LastPlacedDay.Add(Type, Day);
			return true;
		}
	}
	const FString& Id = Data.Services.Types[Type].Id;
	if (!PlaceFailures.Contains(Id))
	{
		Reasons.ValueSort([](int32 A, int32 B) { return A > B; });
		PlaceFailures.Add(Id, FString::Printf(TEXT("dia %d, %d lugares: %s"), Day, Scored.Num(), Reasons.Num() > 0 ? *Reasons.CreateIterator().Key() : TEXT("nenhum candidato")));
	}
	return false;
}

bool FQuadraRobot::PlaceById(const TCHAR* Id, TFunctionRef<double(const FVector2D&)> Score, bool bEssential)
{
	return Place(Sim.GetData().Services.FindType(Id), Score, bEssential);
}

void FQuadraRobot::Begin()
{
	Home = Sim.GetHomeCenter();
	BuildRing(1);
	BuildPending();
	// A ligação com a rodovia de fora: pelo eixo da grade que aponta para ela (vira rua da grade quando a cidade
	// crescer) e, se a ponta não cair no eixo, uma perna reta até ela.
	{
		const FVector2D Inner = Sim.GetTrade().GetConnectionInner();
		const FVector2D Rel = Inner - Home;
		const bool bAlongX = FMath::Abs(Rel.X) >= FMath::Abs(Rel.Y);
		const double Half = Ring * Block;
		const FVector2D From = Home + (bAlongX ? FVector2D(FMath::Sign(Rel.X) * Half, 0.0) : FVector2D(0.0, FMath::Sign(Rel.Y) * Half));
		const FVector2D Corner = bAlongX ? FVector2D(Inner.X, Home.Y) : FVector2D(Home.X, Inner.Y);
		const TPair<FVector2D, FVector2D> Legs[] = { { From, Corner }, { Corner, Inner } };
		for (const TPair<FVector2D, FVector2D>& Leg : Legs)
		{
			if (FVector2D::Distance(Leg.Key, Leg.Value) > 8.0)
			{
				FRoadRequest Request;
				Request.From = Leg.Key;
				Request.To = Leg.Value;
				Request.Type = RoadType;
				Run(MakeUnique<FCmdBuildRoad>(Request));
			}
		}
		Notes = FString::Printf(TEXT("casa (%.0f, %.0f), ponta da rodovia (%.0f, %.0f)"), Home.X, Home.Y, Inner.X, Inner.Y);
	}
	// Primeiro o que faz a cidade nascer (zonas do primeiro anel, energia, água, esgoto); o segundo anel vai para a
	// fila e sai conforme o caixa deixa (no Difícil o caixa do começo não paga tudo de uma vez).
	ZoneReady();
	KeepUtilities();
	BuildRing(2);
	BuildPending();
	ZoneReady();
	PlaceById(TEXT("escola_fundamental"), [this](const FVector2D& P) { return 1000.0 - FVector2D::Distance(P, Home); });
	PlaceById(TEXT("cemiterio"), [this](const FVector2D& P) { return FVector2D::Distance(P, Home); });
	LastExpandDay = 0;
}

void FQuadraRobot::KeepUtilities()
{
	const FCityServices& S = Sim.GetServices();
	auto Far = [this](const FVector2D& P)
	{
		// Longe do centro e, se der, na cunha da indústria (a leste).
		const FVector2D Rel = P - Home;
		const double Angle = FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Rel.Y, Rel.X)));
		return Rel.Size() + (Angle < 35.0 ? 2000.0 : 0.0);
	};
	// Vila pequena (ciclo 7): gerador e poço, que custam e mantêm pouco; depois, usina e estação.
	const bool bSmall = Sim.GetPopulation() < 700;
	const struct { EServiceKind Kind; const TCHAR* Id; } Utilities[] = {
		{ EServiceKind::Power, bSmall ? TEXT("gerador") : TEXT("usina") }, { EServiceKind::Water, bSmall ? TEXT("poco") : TEXT("estacao_agua") },
		{ EServiceKind::Sewage, TEXT("tratamento_esgoto") } };
	bSavingForUtility = false;
	for (const auto& U : Utilities)
	{
		const FServiceTotals& T = S.GetTotals(U.Kind);
		if (T.Providers == 0 || T.Demand > T.Capacity * 0.75)
		{
			// Sem energia e água nada cresce; o esgoto só polui, então espera o caixa aguentar. Energia ou água que
			// não coube no caixa vira poupança: nada de serviço nem rua até ela sair (o Difícil do ciclo 4 parou assim).
			const bool bEssential = U.Kind != EServiceKind::Sewage;
			if (!PlaceById(U.Id, Far, bEssential) && bEssential && T.Demand > T.Capacity * 0.9)
			{
				bSavingForUtility = true;
			}
		}
	}
}

void FQuadraRobot::KeepServices()
{
	const FCityData& Data = Sim.GetData();
	if (Sim.GetPopulation() < 150)
	{
		return;
	}
	// Lixo antes de tudo: coleta sem aterro manda o lixo para fora, e isso custa mais que o imposto do prédio.
	const FGarbageDay& G = Sim.GetServices().GetGarbage();
	// Aterro novo antes de o de agora encher: faltando menos de 60 dias, ele é essencial (o lixo para fora custa caro).
	const double DaysLeft = G.Landfilled > 0.0 ? (G.LandfillCapacity - G.LandfillStored) / G.Landfilled : TNumericLimits<double>::Max();
	// Ciclo 18: com mais de 10% dos prédios sujos de lixo, aterro e coleta viram essenciais.
	int32 Dirty = 0, Zoned = 0;
	Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
	{
		Zoned += B.IsPublic() ? 0 : 1;
		Dirty += !B.IsPublic() && Sim.TrashDirtOf(B) > 0.5 ? 1 : 0;
	});
	const bool bDirty = Zoned > 0 && Dirty > Zoned / 10;
	if (G.LandfillCapacity <= 0.0 ? (G.Collected > 0.0 || Sim.GetPopulation() > 400) : DaysLeft < 90.0)
	{
		PlaceById(TEXT("aterro"), [this](const FVector2D& P) { return FVector2D::Distance(P, Home); }, G.Exported > 0.0 || DaysLeft < 60.0 || bDirty);
	}
	for (const FRobotService& Service : RobotServices)
	{
		if (Service.Kind == EServiceKind::Garbage && Sim.GetServices().GetGarbage().LandfillCapacity <= 0.0)
		{
			continue;
		}
		const int32 Type = Data.Services.FindType(Service.Building);
		if (Type == INDEX_NONE || !Sim.IsUnlocked(EUnlockKind::Public, Type))
		{
			continue;
		}
		const int32* Last = LastPlacedDay.Find(Type);
		if (Last && Day - *Last < 20)
		{
			continue;
		}
		if (CoverageOf(Sim, Service.Kind) >= 0.85)
		{
			continue;
		}
		TArray<FVector2D> Uncovered;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (!B.IsPublic() && !B.bAbandoned && !B.HasCoverage(static_cast<int32>(Service.Kind)))
			{
				Uncovered.Add(B.Center);
			}
		});
		const double Reach = Data.Services.Types[Type].RadiusM * 0.7;
		const double ReachSq = Reach * Reach;
		// Ciclo 9: com 3% ou mais doentes, o posto é essencial (a doença tira felicidade e, no Difícil, chama a revolta).
		const bool bEssential = (Service.Kind == EServiceKind::Health && Sim.GetLandValue().MeanSick() >= 0.03) || (Service.Kind == EServiceKind::Garbage && bDirty);
		Place(Type, [&Uncovered, ReachSq](const FVector2D& P)
		{
			double Count = 0.0;
			for (const FVector2D& U : Uncovered)
			{
				Count += FVector2D::DistSquared(P, U) < ReachSq ? 1.0 : 0.0;
			}
			return Count > 0.0 ? Count : -1.0;
		}, bEssential);
	}
	if (Sim.GetPopulation() > 5000 && G.Exported > 0.0)
	{
		PlaceById(TEXT("reciclagem"), [this](const FVector2D& P) { return FVector2D::Distance(P, Home); });
	}
	const FServiceTotals& Cemetery = Sim.GetServices().GetTotals(EServiceKind::Cemetery);
	if (Cemetery.Providers > 0 && Cemetery.Used > Cemetery.Capacity * 0.8)
	{
		PlaceById(TEXT("cemiterio"), [this](const FVector2D& P) { return FVector2D::Distance(P, Home); });
	}
	// Hospital quando a cidade passa de 5 mil: cobre de longe.
	const int32 Hospital = Data.Services.FindType(TEXT("hospital"));
	if (Hospital != INDEX_NONE && Sim.GetPopulation() > 5000 && Sim.GetServices().GetTotals(EServiceKind::Health).Unserved > 200 && !LastPlacedDay.Contains(Hospital))
	{
		Place(Hospital, [this](const FVector2D& P) { return 2000.0 - FVector2D::Distance(P, Home); });
	}
}

void FQuadraRobot::KeepSchools()
{
	const FEducationStats& E = Sim.GetEducation().GetStats();
	for (int32 Stage = 0; Stage < 4; ++Stage)
	{
		const double Seats = E.Seats[Stage] + E.PrivateSeats[Stage];
		if (E.Wanting[Stage] < 60.0 || E.Wanting[Stage] < Seats * 0.95)
		{
			continue;
		}
		const int32 Type = Sim.GetData().Services.FindType(SchoolByStage[Stage]);
		const int32* Last = LastPlacedDay.Find(Type);
		if (Type == INDEX_NONE || (Last && Day - *Last < 30))
		{
			continue;
		}
		PlaceById(SchoolByStage[Stage], [this](const FVector2D& P) { return 3000.0 - FVector2D::Distance(P, Home); });
	}
}

void FQuadraRobot::KeepCivic()
{
	const FCityData& Data = Sim.GetData();
	auto Near = [this](const FVector2D& P) { return 3000.0 - FVector2D::Distance(P, Home); };
	// Exército: o quartel antes da população do golpe e o soldo no nível mais barato que deixa a força com folga.
	const FPolitics& P = Sim.GetPolitics();
	const FPoliticsConfig& PC = Data.Politics;
	if (PC.Governments.IsValidIndex(P.GetGovernment()))
	{
		const FGovernmentType& G = PC.Governments[P.GetGovernment()];
		if (G.CoupMinPopulation > 0 && Sim.GetPopulation() > G.CoupMinPopulation * 0.6)
		{
			// Perto da população do golpe o quartel é essencial: o robô para de expandir até juntar o dinheiro dele.
			if (!CivicDone.Contains(TEXT("quartel")) && PlaceById(TEXT("quartel"), Near, true))
			{
				CivicDone.Add(TEXT("quartel"));
			}
			bSavingForBarracks = !CivicDone.Contains(TEXT("quartel")) && Sim.IsUnlocked(EUnlockKind::Public, Data.Services.FindType(TEXT("quartel")));
			const double Needed = FMath::Max(1.0, PC.ArmyNeededBase + PC.ArmyNeededPerResident * Sim.GetPopulation());
			int32 Level = PC.ArmyLevelCost.Num() - 1;
			for (int32 L = 0; L < PC.ArmyLevelCost.Num(); ++L)
			{
				if (PC.ArmyLevelCost[L] / Needed >= G.CoupBelow * 1.5)
				{
					Level = L;
					break;
				}
			}
			if (CivicDone.Contains(TEXT("quartel")) && Level != P.GetArmyLevel())
			{
				Run(MakeUnique<FCmdSetArmy>(Level));
			}
		}
	}
	for (const TCHAR* Id : { TEXT("prefeitura"), TEXT("banco"), TEXT("tribunal") })
	{
		if (CivicDone.Contains(Id))
		{
			continue;
		}
		const int32 Type = Data.Services.FindType(Id);
		if (Type != INDEX_NONE && Sim.IsUnlocked(EUnlockKind::Public, Type) && Place(Type, Near))
		{
			CivicDone.Add(Id);
		}
	}
	// Ônibus: uma garagem e uma linha em volta do centro quando a cidade passa de 2 mil.
	if (!CivicDone.Contains(TEXT("onibus")) && Sim.GetPopulation() > 2000 && Ring >= 2)
	{
		const int32 Depot = Data.Services.FindType(TEXT("garagem_onibus"));
		if (Depot == INDEX_NONE || !Sim.IsUnlocked(EUnlockKind::Public, Depot))
		{
			return;
		}
		if (!LastPlacedDay.Contains(Depot) && !Place(Depot, Near))
		{
			return;
		}
		TArray<int32> Stops;
		const double H = 0.5;
		const FVector2D Loop[] = { FVector2D(-H, -1), FVector2D(H, -1), FVector2D(1, -H), FVector2D(1, H), FVector2D(H, 1), FVector2D(-H, 1), FVector2D(-1, H), FVector2D(-1, -H) };
		for (const FVector2D& L : Loop)
		{
			TSet<int32> Before;
			for (int32 i = 0; i < Sim.GetTransit().NumStopSlots(); ++i)
			{
				if (Sim.GetTransit().IsStopAlive(i)) { Before.Add(i); }
			}
			if (Run(MakeUnique<FCmdPlaceBusStop>(Home + L * Block)))
			{
				for (int32 i = 0; i < Sim.GetTransit().NumStopSlots(); ++i)
				{
					if (Sim.GetTransit().IsStopAlive(i) && !Before.Contains(i)) { Stops.Add(i); }
				}
			}
		}
		if (Stops.Num() >= 2)
		{
			Run(MakeUnique<FCmdCreateBusLine>(Stops, 3));
		}
		CivicDone.Add(TEXT("onibus"));
	}
}

void FQuadraRobot::KeepTaxes()
{
	const FMonthReport& Month = Sim.GetEconomy().GetLastMonth();
	const int32 Key = Month.Year * 12 + Month.Month;
	if (Key == LastTaxMonth || Month.Year == 0)
	{
		return;
	}
	LastTaxMonth = Key;
	if (Sim.GetOptions().Sandbox.InfiniteMoney())
	{
		return;
	}
	const FCityData& Data = Sim.GetData();
	const int64 Expenses = FMath::Max<int64>(1, Month.Expenses());
	int32 Step = 0;
	if (Month.Balance() < 0 && Sim.GetMoney() < Expenses * 6)
	{
		Step = 1;
	}
	else if (Month.Balance() > Month.Income() / 4 && Sim.GetMoney() > Expenses * 12 && Sim.GetPolitics().GetHappiness() < 0.5)
	{
		Step = -1;
	}
	// Agitação subindo com a aprovação abaixo do limite: imposto mais baixo vale mais que o caixa, se ele aguenta um mês.
	const FPolitics& P = Sim.GetPolitics();
	if (Data.Politics.Governments.IsValidIndex(P.GetGovernment()) && P.GetUnrest() >= Data.Politics.ProtestAt * 0.5
		&& P.GetApproval() < Data.Politics.Governments[P.GetGovernment()].UnrestBelow && Sim.GetMoney() > Expenses)
	{
		Step = -1;
	}
	if (Step != 0)
	{
		for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
		{
			// P5: a zona de densidade segue o imposto da origem; mudar as duas daria o passo duas ou três vezes.
			if (Data.Buildings.TypesZone(Zone) != Zone)
			{
				continue;
			}
			const int32 Now = Sim.GetEconomy().GetTax(Zone);
			const int32 Next = FMath::Clamp(Now + Step, FMath::Max(Data.Economy.MinTax, Data.Economy.DefaultTax - 3), FMath::Min(Data.Economy.MaxTax, Data.Economy.DefaultTax + 6));
			if (Next != Now)
			{
				Run(MakeUnique<FCmdSetTax>(Zone, Next));
			}
		}
	}
	// Caixa no vermelho: um empréstimo, se o banco deixar.
	if (Sim.GetMoney() < 0)
	{
		Run(MakeUnique<FCmdTakeLoan>(0));
	}
}

void FQuadraRobot::KeepCalm()
{
	const FPolitics& P = Sim.GetPolitics();
	const FPoliticsConfig& PC = Sim.GetData().Politics;
	const int32 Policy = PC.FindPolicy(TEXT("saude_gratuita"));
	if (Policy == INDEX_NONE || !PC.Governments.IsValidIndex(P.GetGovernment()))
	{
		return;
	}
	// O limite da agitação já vem com a dificuldade (no Difícil, 0,42).
	const double Below = PC.Governments[P.GetGovernment()].UnrestBelow;
	if (!P.IsPolicyActive(Policy))
	{
		const bool bRising = P.GetUnrest() >= PC.ProtestAt * 0.5 && P.GetApproval() < Below;
		const bool bAffordable = Sim.GetOptions().Sandbox.InfiniteMoney() || Sim.GetMoney() > PC.Policies[Policy].CostPerMonth * 3;
		if (bRising && bAffordable && FCmdSetPolicy(Policy, true).Validate(Sim).bOk)
		{
			Run(MakeUnique<FCmdSetPolicy>(Policy, true));
		}
	}
	else if (P.GetUnrest() <= 0.0 && P.GetApproval() > Below + 0.08)
	{
		Run(MakeUnique<FCmdSetPolicy>(Policy, false));
	}
}

void FQuadraRobot::Think()
{
	++Day;
	if (Sim.IsGameOver() || Sim.GetEconomy().IsBankrupt())
	{
		return;
	}
	KeepUtilities();
	if (Day % 5 == 0 && !bSavingForUtility)
	{
		// Juntando para o quartel: só ele (o KeepCivic põe) e nada de serviço novo até sair.
		if (!bSavingForBarracks)
		{
			KeepServices();
			KeepSchools();
		}
		KeepCivic();
	}
	KeepTaxes();
	if (Day % 5 == 0)
	{
		KeepCalm();
	}
	// Cidade infeliz (abaixo da felicidade em que a imigração enche): praça e cemitério, que são baratos, antes de rua.
	const bool bUnhappy = Sim.GetPolitics().GetHappiness() < Sim.GetData().Economy.MigrationHappyFull && Sim.GetPopulation() > 100;
	if (bUnhappy && Day % 5 == 0 && !bSavingForUtility)
	{
		if (Sim.GetServices().GetTotals(EServiceKind::Cemetery).Providers == 0)
		{
			PlaceById(TEXT("cemiterio"), [this](const FVector2D& P) { return FVector2D::Distance(P, Home); }, true);
		}
		if (CoverageOf(Sim, EServiceKind::Leisure) < 0.85)
		{
			PlaceById(TEXT("praca"), [this](const FVector2D& P) { return 2000.0 - FVector2D::Distance(P, Home); }, true);
		}
	}
	// Anel novo quando os lotes livres acabam e o caixa aguenta.
	const FCityData& Data = Sim.GetData();
	int32 FreeLots = 0;
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		FreeLots += Sim.GetFreeLots(Zone);
	}
	const int32 FreeHomes = Sim.GetFreeLots(FMath::Max(0, Data.Zones.FindType(TEXT("residencial"))));
	if (Pending.Num() == 0 && Ring < MaxRing && Day - LastExpandDay >= 20 && (FreeHomes < 12 || FreeLots < 30))
	{
		BuyPlotsFor(Ring + 1);
		BuildRing(Ring + 1);
		LastExpandDay = Day;
	}
	if (Pending.Num() > 0 && !bSavingForBarracks && !bSavingForUtility)
	{
		BuildPending();
		ZoneReady();
	}
}

FString FQuadraRobot::CsvHeader()
{
	FString Header = TEXT("dia;populacao;capacidade;dem_res;dem_com;dem_ind;dem_esc;dem_cb;dem_cm;dem_ca;desemprego;vagas_livres;")
		TEXT("lotes_res;lotes_com;lotes_ind;lotes_esc;caixa;receita_mes;despesa_mes;felicidade;aprovacao;viagem_s;congestionamento;eficiencia;veiculos;");
	for (const FRobotService& S : RobotServices)
	{
		Header += FString::Printf(TEXT("cob_%s;"), S.Column);
	}
	Header += TEXT("energia_uso;energia_cap;agua_uso;agua_cap;esgoto_uso;esgoto_cap;predios;abandonados;n1;n2;n3;n4;n5;anel;terrenos;marco;chegaram;sairam;ms_dia;avisos;lixo_coletado;lixo_aterro;lixo_fora;aterro_cheio;aterro_cap;viagens;viagens_chegaram;desistiram;sem_caminho;faliu;manut_estradas;manut_predios;manut_servicos;imposto_res;imposto_com;imposto_ind;imposto_esc;crime;fogo_agora;queimados_mes;doentes;merc_recebida;merc_de_fora;agitacao;imposto_medio;lixo_sujo");
	return Header;
}

FString FQuadraRobot::CsvLine(const FCitySimulation& Sim, int32 Day, int32 RingNow, double MsPerDay, double TripSeconds, double Congestion, int32 Warnings,
	int32 BurnedThisMonth)
{
	const FCityData& Data = Sim.GetData();
	const FEconomy& E = Sim.GetEconomy();
	const FCityStats& S = E.GetStats();
	auto Zone = [&Data](const TCHAR* Id) { return Data.Zones.FindType(Id); };
	auto Demand = [&E](int32 Z) { return Z == INDEX_NONE ? 0.0 : E.GetDemand(Z); };
	auto Lots = [&Sim](int32 Z) { return Z == INDEX_NONE ? 0 : Sim.GetFreeLots(Z); };
	const int32 Res = Zone(TEXT("residencial")), Com = Zone(TEXT("comercial")), Ind = Zone(TEXT("industrial")), Off = Zone(TEXT("escritorio"));
	const FMonthReport& M = E.GetLastMonth();
	FString Line = FString::Printf(TEXT("%d;%lld;%lld;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.4f;%lld;%d;%d;%d;%d;%lld;%lld;%lld;%.3f;%.3f;%.1f;%.3f;%.3f;%d;"),
		Day, S.Residents, S.HousingCapacity, Demand(Res), Demand(Com), Demand(Ind), Demand(Off), E.GetClassDemand(0), E.GetClassDemand(1), E.GetClassDemand(2),
		S.UnemploymentRate(), S.FreeJobs, Lots(Res), Lots(Com), Lots(Ind), Lots(Off), Sim.GetMoney(), M.Income(), M.Expenses(),
		Sim.GetPolitics().GetHappiness(), Sim.GetPolitics().GetApproval(), TripSeconds, Congestion, Sim.GetTraffic().GetStats().CommuteEfficiency,
		Sim.GetTraffic().GetStats().Vehicles);
	for (const FRobotService& Service : RobotServices)
	{
		Line += FString::Printf(TEXT("%.3f;"), CoverageOf(Sim, Service.Kind));
	}
	const FCityServices& Sv = Sim.GetServices();
	int32 PerLevel[6] = {};
	Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
	{
		if (!B.IsPublic() && !B.bAbandoned)
		{
			++PerLevel[FMath::Clamp(Data.Buildings.Types[B.Type].Level, 0, 5)];
		}
	});
	const FMigrationDay& Mig = E.GetMigration();
	const FTrafficStats& T = Sim.GetTraffic().GetStats();
	const FGarbageDay& G = Sv.GetGarbage();
	Line += FString::Printf(TEXT("%.0f;%.0f;%.0f;%.0f;%.0f;%.0f;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%.2f;%d;%.1f;%.1f;%.1f;%.0f;%.0f;%lld;%lld;%lld;%lld;%d;%lld;%lld;%lld;%d;%d;%d;%d"),
		Sv.GetTotals(EServiceKind::Power).Demand, Sv.GetTotals(EServiceKind::Power).Capacity, Sv.GetTotals(EServiceKind::Water).Demand, Sv.GetTotals(EServiceKind::Water).Capacity,
		Sv.GetTotals(EServiceKind::Sewage).Demand, Sv.GetTotals(EServiceKind::Sewage).Capacity, Sim.GetBuildings().Num(), Sv.GetAbandoned(),
		PerLevel[1], PerLevel[2], PerLevel[3], PerLevel[4], PerLevel[5], RingNow, Sim.GetPlots().NumOwned(), Sim.GetProgression().GetReached(),
		static_cast<int32>(Mig.Arrived), static_cast<int32>(Mig.Left), MsPerDay, Warnings, G.Collected, G.Landfilled, G.Exported, G.LandfillStored, G.LandfillCapacity, T.Spawned, T.Arrived, T.GaveUp, T.NoRoute, E.IsBankrupt() ? 1 : 0,
		M.RoadUpkeep, M.BuildingUpkeep, M.ServiceUpkeep, Res == INDEX_NONE ? 0 : E.GetTax(Res), Com == INDEX_NONE ? 0 : E.GetTax(Com), Ind == INDEX_NONE ? 0 : E.GetTax(Ind),
		Off == INDEX_NONE ? 0 : E.GetTax(Off));
	Line += FString::Printf(TEXT(";%.3f;%d;%d"), Sim.GetLandValue().MeanCrime(), Sim.GetFireDay().Burning, BurnedThisMonth);
	Line += FString::Printf(TEXT(";%.4f"), Sim.GetLandValue().MeanSick());
	Line += FString::Printf(TEXT(";%.3f;%.3f"), Sim.GetTrade().GetFigures().Goods.Satisfaction, Sim.GetTrade().GetFigures().Goods.ImportShare);
	double TaxSum = 0.0;
	const int32 ZoneCount = Sim.GetData().Zones.Types.Num();
	for (int32 Z = 0; Z < ZoneCount; ++Z)
	{
		TaxSum += Sim.GetEconomy().GetTax(Z);
	}
	Line += FString::Printf(TEXT(";%.3f;%.1f"), Sim.GetPolitics().GetUnrest(), ZoneCount > 0 ? TaxSum / ZoneCount : 0.0);
	int32 Dirty = 0, Zoned = 0;
	Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
	{
		Zoned += B.IsPublic() ? 0 : 1;
		Dirty += !B.IsPublic() && Sim.TrashDirtOf(B) >= 1.0 ? 1 : 0;
	});
	Line += FString::Printf(TEXT(";%.3f"), Zoned > 0 ? static_cast<double>(Dirty) / Zoned : 0.0);
	return Line;
}

FRobotResult FQuadraRobot::Play(const FCityData& BaseData, const FRobotScenario& Scenario, const FString& OutDir, const FString& GameVersion)
{
	FRobotResult Result;
	Result.Scenario = Scenario.Id;

	FWorldOptions Options = FWorldOptions::Defaults(BaseData);
	Options.Seed = Scenario.Seed;
	Options.CityName = FString::Printf(TEXT("Robô %s"), *Scenario.Id);
	const int32 Preset = BaseData.Difficulty.Find(Scenario.Difficulty);
	if (Preset != INDEX_NONE)
	{
		Options.Difficulty = BaseData.Difficulty.Presets[Preset];
	}
	Options.Sandbox.bEnabled = Scenario.bSandbox;

	FRobotLogCounter Log;
	GLog->AddOutputDevice(&Log);

	FCitySimulation Sim;
	Sim.StartNewWorld(BaseData, Options);
	FQuadraRobot Robot(Sim);
	Robot.SetMaxRing(Scenario.MaxRing);
	Robot.Begin();

	const FCityData& Data = Sim.GetData();
	const int32 Days = Scenario.Years * 360;
	TArray<FString> Lines;
	Lines.Add(CsvHeader());
	TArray<double> DayMs;
	DayMs.Reserve(Days);
	TArray<FCitySimulation::FDayProfile> Profiles;
	Profiles.Reserve(Days);
	double MonthMs = 0.0;
	int32 MonthDays = 0;
	const FTrafficStats& T = Sim.GetTraffic().GetStats();
	double TripMark = T.TripSeconds, FreeMark = T.TripFreeSeconds;
	int64 TimedMark = T.TimedTrips;
	double TripSeconds = 0.0, Congestion = 1.0;
	int64 StallBase = 0;
	int32 Burned = 0;
	int32 StallFrom = 0;
	for (int32 Day = 1; Day <= Days; ++Day)
	{
		const double Start = FPlatformTime::Seconds();
		for (int32 s = 0; s < Data.General.StepsPerDay; ++s)
		{
			Sim.Step();
		}
		Sim.ApplyPendingCommands();
		const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
		MonthMs += Ms;
		++MonthDays;
		DayMs.Add(Ms);
		Profiles.Add(Sim.GetDayProfile());
		Burned += Sim.GetFireDay().BurnedDown;
		Robot.Think();

		const int64 Pop = Sim.GetPopulation();
		Result.PeakPopulation = FMath::Max(Result.PeakPopulation, Pop);
		const int64 Marks[4] = { 1000, 5000, 10000, 30000 };
		for (int32 i = 0; i < 4; ++i)
		{
			if (Result.DayAt[i] < 0 && Pop >= Marks[i])
			{
				Result.DayAt[i] = Day;
			}
		}
		// Estagnação: dias seguidos sem passar 2% acima do começo do trecho (a partir de 200 moradores).
		if (Pop > StallBase * 1.02 || Pop < 200)
		{
			StallBase = Pop;
			StallFrom = Day;
		}
		else if (Day - StallFrom > Result.LongestStallDays)
		{
			Result.LongestStallDays = Day - StallFrom;
			Result.StallStartDay = StallFrom;
		}

		if (Day % 30 == 0 || Day == Days)
		{
			const int64 Timed = T.TimedTrips - TimedMark;
			if (Timed > 0)
			{
				TripSeconds = (T.TripSeconds - TripMark) / Timed;
				Congestion = (T.TripSeconds - TripMark) / FMath::Max(1.0, T.TripFreeSeconds - FreeMark);
			}
			TripMark = T.TripSeconds;
			FreeMark = T.TripFreeSeconds;
			TimedMark = T.TimedTrips;
			int32 Warnings;
			{
				FScopeLock Lock(&Log.Guard);
				Warnings = Log.Warnings;
			}
			Lines.Add(CsvLine(Sim, Day, Robot.GetRing(), MonthDays > 0 ? MonthMs / MonthDays : 0.0, TripSeconds, Congestion, Warnings, Burned));
			Burned = 0;
			MonthMs = 0.0;
			MonthDays = 0;
		}
		if (Sim.IsGameOver() || Sim.GetEconomy().IsBankrupt())
		{
			Result.bGameOver = true;
			Result.Notes = FString::Printf(TEXT("%s no dia %d; "), Sim.GetEconomy().IsBankrupt() ? TEXT("falência") : TEXT("fim de jogo"), Day);
			Result.Days = Day;
			break;
		}
		Result.Days = Day;
	}
	GLog->RemoveOutputDevice(&Log);

	const FCityStats& S = Sim.GetEconomy().GetStats();
	Result.Population = S.Residents;
	Result.Money = Sim.GetMoney();
	Result.Happiness = Sim.GetPolitics().GetHappiness();
	Result.Approval = Sim.GetPolitics().GetApproval();
	Result.Unemployment = S.UnemploymentRate();
	Result.FreeJobs = S.FreeJobs;
	Result.Buildings = Sim.GetBuildings().Num();
	Result.Abandoned = Sim.GetServices().GetAbandoned();
	Result.Ring = Robot.GetRing();
	Result.PlotsOwned = Sim.GetPlots().NumOwned();
	Result.Milestone = Sim.GetProgression().GetReached();
	Result.MeanTripSeconds = TripSeconds;
	Result.Congestion = Congestion;
	Result.CommuteEfficiency = T.CommuteEfficiency;
	for (const FRobotService& Service : RobotServices)
	{
		Result.Coverage.Add(Service.Column, CoverageOf(Sim, Service.Kind));
	}
	Result.Warnings = Log.Warnings;
	Result.Errors = Log.Errors;
	Result.FirstProblems = Log.First;
	// Tempo de simulação dos últimos 360 dias jogados (a cidade maior é a que pesa).
	for (int32 i = FMath::Max(0, DayMs.Num() - 360); i < DayMs.Num(); ++i)
	{
		Result.MsPerDay += DayMs[i];
		Result.WorstMsPerDay = FMath::Max(Result.WorstMsPerDay, DayMs[i]);
	}
	Result.MsPerDay /= FMath::Max(1, FMath::Min(360, DayMs.Num()));
	Result.CommandsOk = Robot.GetCommandsOk();
	Result.CommandsRejected = Robot.GetCommandsRejected();
	Result.Notes += Robot.GetNotes();

	IFileManager::Get().MakeDirectory(*OutDir, true);
	FFileHelper::SaveStringArrayToFile(Lines, *FPaths::Combine(OutDir, Scenario.Id + TEXT(".csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetStringField(TEXT("cenario"), Result.Scenario);
	Json->SetStringField(TEXT("dificuldade"), Scenario.Difficulty);
	Json->SetBoolField(TEXT("sandbox"), Scenario.bSandbox);
	Json->SetNumberField(TEXT("dias"), Result.Days);
	Json->SetNumberField(TEXT("populacao"), Result.Population);
	Json->SetNumberField(TEXT("pico"), Result.PeakPopulation);
	const TCHAR* MarkNames[4] = { TEXT("dia_1000"), TEXT("dia_5000"), TEXT("dia_10000"), TEXT("dia_30000") };
	for (int32 i = 0; i < 4; ++i)
	{
		Json->SetNumberField(MarkNames[i], Result.DayAt[i]);
	}
	Json->SetNumberField(TEXT("maior_estagnacao_dias"), Result.LongestStallDays);
	Json->SetNumberField(TEXT("estagnacao_desde_dia"), Result.StallStartDay);
	Json->SetNumberField(TEXT("caixa"), static_cast<double>(Result.Money));
	Json->SetNumberField(TEXT("felicidade"), Result.Happiness);
	Json->SetNumberField(TEXT("aprovacao"), Result.Approval);
	Json->SetNumberField(TEXT("desemprego"), Result.Unemployment);
	Json->SetNumberField(TEXT("vagas_livres"), static_cast<double>(Result.FreeJobs));
	Json->SetNumberField(TEXT("predios"), Result.Buildings);
	Json->SetNumberField(TEXT("abandonados"), Result.Abandoned);
	Json->SetNumberField(TEXT("anel"), Result.Ring);
	Json->SetNumberField(TEXT("terrenos"), Result.PlotsOwned);
	Json->SetNumberField(TEXT("marco"), Result.Milestone);
	Json->SetNumberField(TEXT("viagem_s"), Result.MeanTripSeconds);
	Json->SetNumberField(TEXT("congestionamento"), Result.Congestion);
	Json->SetNumberField(TEXT("eficiencia_trabalho"), Result.CommuteEfficiency);
	TSharedRef<FJsonObject> Cov = MakeShared<FJsonObject>();
	for (const TPair<FString, double>& Pair : Result.Coverage)
	{
		Cov->SetNumberField(Pair.Key, Pair.Value);
	}
	Json->SetObjectField(TEXT("cobertura"), Cov);
	TSharedRef<FJsonObject> Publics = MakeShared<FJsonObject>();
	{
		TMap<FString, int32> Count;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (B.IsPublic() && Sim.GetData().Services.Types.IsValidIndex(B.PublicType))
			{
				Count.FindOrAdd(Sim.GetData().Services.Types[B.PublicType].Id)++;
			}
		});
		for (const TPair<FString, int32>& Pair : Count)
		{
			Publics->SetNumberField(Pair.Key, Pair.Value);
		}
	}
	Json->SetObjectField(TEXT("publicos"), Publics);
	TSharedRef<FJsonObject> Failures = MakeShared<FJsonObject>();
	for (const TPair<FString, FString>& Pair : Robot.GetPlaceFailures())
	{
		Failures->SetStringField(Pair.Key, Pair.Value);
	}
	Json->SetObjectField(TEXT("sem_lugar"), Failures);
	Json->SetNumberField(TEXT("avisos"), Result.Warnings);
	Json->SetNumberField(TEXT("erros"), Result.Errors);
	TArray<TSharedPtr<FJsonValue>> Problems;
	for (const FString& P : Result.FirstProblems)
	{
		Problems.Add(MakeShared<FJsonValueString>(P));
	}
	Json->SetArrayField(TEXT("primeiros_problemas"), Problems);
	Json->SetNumberField(TEXT("ms_por_dia"), Result.MsPerDay);
	// Perfil dos últimos 360 dias jogados, como o ms por dia.
	TSharedRef<FJsonObject> Profile = MakeShared<FJsonObject>();
	const int32 ProfileFrom = FMath::Max(0, Profiles.Num() - 360);
	for (int32 i = 0; i < FCitySimulation::FDayProfile::Count; ++i)
	{
		double Sum = 0.0;
		for (int32 d = ProfileFrom; d < Profiles.Num(); ++d)
		{
			Sum += Profiles[d].Ms[i];
		}
		Profile->SetNumberField(FCitySimulation::FDayProfile::Name(i), Profiles.Num() > ProfileFrom ? Sum / (Profiles.Num() - ProfileFrom) : 0.0);
	}
	Json->SetObjectField(TEXT("perfil_ms_por_dia"), Profile);
	Json->SetNumberField(TEXT("pior_ms_por_dia"), Result.WorstMsPerDay);
	Json->SetNumberField(TEXT("comandos_ok"), Result.CommandsOk);
	Json->SetNumberField(TEXT("comandos_recusados"), Result.CommandsRejected);
	Json->SetBoolField(TEXT("fim_de_jogo"), Result.bGameOver);
	Json->SetStringField(TEXT("notas"), Result.Notes);
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Json, Writer);
	FFileHelper::SaveStringToFile(Text, *FPaths::Combine(OutDir, Scenario.Id + TEXT(".json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	FText Error;
	if (!QuadraSave::SaveToFile(Sim, GameVersion, FPaths::Combine(OutDir, Scenario.Id + TEXT(".quadra")), Error))
	{
		Result.Notes += FString::Printf(TEXT(" save falhou: %s"), *Error.ToString());
	}
	return Result;
}
