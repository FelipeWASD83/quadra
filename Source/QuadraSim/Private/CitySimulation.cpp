#include "CitySimulation.h"
#include "CitySave.h"
#include "RoadPlanner.h"
#include "QuadraSimLog.h"
#include "Dom/JsonObject.h"
#include "Serialization/MemoryWriter.h"
#include "QuadraText.h"

#define LOCTEXT_NAMESPACE "Quadra.Simulacao"

namespace
{
	constexpr int32 RecentCommandLimit = 8;
}

void FCitySimulation::StartNew(const FCityData& InData)
{
	StartNewWithSeed(InData, InData.General.Seed);
}

void FCitySimulation::StartNewWithSeed(const FCityData& InData, int32 Seed)
{
	FWorldOptions NewOptions = FWorldOptions::Defaults(InData);
	NewOptions.Seed = Seed;
	StartNewWorld(InData, NewOptions);
}

void FCitySimulation::StartNewWorld(const FCityData& InData, const FWorldOptions& InOptions)
{
	BaseData = InData;
	Options = InOptions;
	Data = InData;
	Options.ApplyTo(Data);
	const int32 Seed = Options.Seed;
	Data.General.Seed = Seed;
	Plots.Reset(Data.Plots, Data.General, Seed, Options.StartPlot);
	Terrain.Generate(Data.Terrain, Data.General, Seed, Plots.MakeRegions(Data.Plots));
	Clock.Configure(Data.General);
	Clock.ResetProgress();
	Roads.Reset(Data.Roads.Rules.IndexCellM, Data.Roads.Rules.CurveSampleM);
	Zones.Reset(Data.General.CellSizeM);
	Buildings.Reset();
	Money = Data.General.StartMoney;
	Random.Initialize(Data.General.Seed);
	Economy.Reset(Data, Clock.GetDate());
	Services.Reset();
	Traffic.Reset(Data.General.Seed);
	Transit.Reset();
	Education.Reset();
	Condos.Reset();
	History.Reset();
	Wards.Reset();
	DayPhase = 0;
	PendingBuildingsBefore = 0;
	FMemory::Memzero(PendingDisplaced);
	Pedestrians.Reset(Data.General.Seed);
	LandValue.Reset(Data);
	Progression.Reset();
	Unlocks.Reset();
	Trade.Reset(Data, Terrain);
	Politics.Reset(Data);
	Weather.Reset(Data.Weather, Seed);
	LinkParts();
	if (Data.Trade.bCreateConnection)
	{
		BuildConnection();
	}
	Economy.Refresh(Buildings, Roads, Data);
	Pending.Reset();
	AppliedCount = 0;
	RejectedCount = 0;
	RecentCommands.Reset();
	// Sandbox (11.3): todos os terrenos, dinheiro parado lá em cima, a hora que o jogador escolher.
	if (Options.Sandbox.AllPlots())
	{
		for (int32 Plot = 0; Plot < Plots.Num(); ++Plot)
		{
			Plots.SetOwned(Plot, true);
		}
		Zones.ForceFullSync();
		SyncZones();
	}
	if (Options.Sandbox.InfiniteMoney())
	{
		Money = SandboxMoney;
	}
	Clock.SetHourOffset(Options.Sandbox.WeatherControl() ? Options.Sandbox.HourOffset : 0.0);
	Economy.Refresh(Buildings, Roads, Data);
	UE_LOG(LogCity, Log, TEXT("Partida nova: %s, dinheiro %lld, semente %d, dificuldade %s%s"), *Clock.GetDate().ToString(TEXT("%d/%m/%Y")), Money, Data.General.Seed,
		*Options.Difficulty.Id, Options.Sandbox.bEnabled ? TEXT(", sandbox") : TEXT(""));
}

void FCitySimulation::ReplaceData(const FCityData& InData)
{
	const int32 OldDepth = Data.Zones.MaxDepthCells;
	BaseData = InData;
	Data = InData;
	Options.ApplyTo(Data);
	Clock.Configure(Data.General);
	// A célula do índice espacial só muda numa partida nova; a amostra de curva vale para as próximas curvas.
	Roads.SetCurveSample(Data.Roads.Rules.CurveSampleM);
	if (Data.Zones.MaxDepthCells != OldDepth)
	{
		// Faixa nova com o fundo novo; zona e prédio passam para a célula refeita no mesmo lugar.
		Zones.ForceFullSync();
		SyncZones();
	}
	Economy.OnDataChanged(Data);
	LandValue.OnDataChanged(Data);
	// O educacao.json pode ter entrado ou saído (M17).
	LinkParts();
	RefreshServices();
}

int32 FCitySimulation::Advance(double RealSeconds)
{
	return AdvanceWithTimer(RealSeconds, []() { return FPlatformTime::Seconds(); });
}

int32 FCitySimulation::AdvanceWithTimer(double RealSeconds, TFunctionRef<double()> NowSeconds)
{
	// Entre quadros é sempre fronteira de passo, inclusive pausado: dá para construir com o jogo parado.
	ApplyPendingCommands();
	if (Economy.IsBankrupt())
	{
		// Partida encerrada: o tempo não anda mais (carregar um save recomeça).
		return 0;
	}
	const int32 Steps = Clock.ConsumeRealTime(RealSeconds);
	const double Budget = Data.General.StepBudgetMs / 1000.0;
	const double Start = NowSeconds();
	for (int32 i = 0; i < Steps; ++i)
	{
		// Sempre pelo menos um passo por quadro: o tempo nunca para por causa do orçamento.
		if (Budget > 0.0 && i > 0 && NowSeconds() - Start > Budget)
		{
			Clock.DropSteps(Steps - i);
			return i;
		}
		Step();
	}
	return Steps;
}

void FCitySimulation::LinkParts()
{
	Zones.SetTerrain(&Terrain);
	Zones.SetPlots(&Plots);
	Trade.SetSources(&Terrain, &LandValue);
	Buildings.SetTrade(&Trade);
	LandValue.SetLotCoverage(&Zones, &Services.GetLotCoverageArray(), &Services.GetLotStrengthArray());
	Traffic.SetTransit(&Transit);
	Traffic.SetCondos(&Condos);
	Services.SetCondos(&Condos);
	Services.SetFunding(&Economy.GetExtras());
	Education.SetFunding(&Economy.GetExtras());
	Education.SetLand(&LandValue);
	Economy.SetCondos(Data.Economy.bCondos ? &Condos : nullptr);
	Economy.SetWards(&Wards);
	Politics.SetWards(&Wards);
	Wards.SetCity(&Politics);
	Economy.SetEducation(FEducationSystem::IsEnabled(Data) ? &Education : nullptr);
	// Sandbox sem fim de jogo (11.3): ninguém se revolta, ninguém dá golpe, a cidade não fale.
	Economy.SetBankruptcyAllowed(!Options.Sandbox.NoGameOver());
	Politics.SetCalm(Options.Sandbox.NoGameOver());
	Politics.SetTaxExtras(&Economy.GetExtras());
	// O castigo do cemitério sai do estado da educação (que vai no save), não fica só na política.
	Politics.SetCemeteryPenalty(FEducationSystem::IsEnabled(Data) && Education.GetStats().bCemeteryFull ? Data.Education.NoCemeteryHappiness : 0.0);
	UpdateLockedZones();
}

void FCitySimulation::UpdateLockedZones()
{
	TArray<bool> Locked;
	Locked.Init(false, Data.Zones.Types.Num());
	for (int32 Zone = 0; Zone < Locked.Num(); ++Zone)
	{
		Locked[Zone] = !Unlocks.IsUnlocked(EUnlockKind::Zone, Zone, *this);
	}
	Economy.SetLockedZones(Locked);
}

FCitySimulation::FLevelReport FCitySimulation::DescribeLevel(int32 Index) const
{
	FLevelReport R;
	if (!Buildings.IsAlive(Index) || Buildings.Get(Index).IsPublic())
	{
		return R;
	}
	const FBuilding& B = Buildings.Get(Index);
	const FBuildingType& Type = Data.Buildings.Types[B.Type];
	const FLandValueConfig& L = Data.LandValue;
	const EZoneRole Role = Data.Zones.Types.IsValidIndex(B.Zone) ? Data.Zones.Types[B.Zone].Role : EZoneRole::Housing;
	const bool bHousing = Role == EZoneRole::Housing;
	R.bValid = true;
	R.Level = Type.Level;
	const int32 Next = Type.Level + 1;
	R.bTop = Next > Data.Buildings.MaxLevelIn(B.Zone) || !Data.Buildings.Types.ContainsByPredicate([&](const FBuildingType& T)
	{
		return T.Zone == Data.Buildings.TypesZone(B.Zone) && T.Level == Next && T.Resource == Type.Resource && (!bHousing || T.Class == Type.Class);
	});
	R.MilestoneLevel = Data.Progression.MaxLevelAt(Progression.GetReached());
	R.bMilestone = Type.Level < R.MilestoneLevel;
	R.Value = LandValue.BuildingValue(B, Data);
	R.ValueNeeded = L.LevelMinimum.IsValidIndex(Type.Level) ? L.LevelMinimum[Type.Level] : 0.0;
	R.Services = FLandValueGrid::ServiceCount(B);
	R.ServicesNeeded = L.LevelServices.IsValidIndex(Type.Level) ? L.LevelServices[Type.Level] : 0;
	R.bPower = B.bPower;
	R.bWater = B.bWater;
	R.bDemand = !bHousing || Economy.GetClassDemand(FMath::Clamp(Type.Class, 0, CitizenClassCount - 1)) > 0.0;
	R.bPost = Role != EZoneRole::Office || Next < Data.Services.OfficePostLevel || B.HasCoverage(static_cast<int32>(EServiceKind::Post));
	R.DaysReady = B.DaysToLevelUp;
	R.DaysNeeded = L.DaysToLevelUp;
	return R;
}

void FCitySimulation::CountFreeLots()
{
	const int32 ZoneCount = Data.Zones.Types.Num();
	FreeLots.Init(0, ZoneCount);
	// Lote livre é a frente onde cabe algum prédio de nível 1 que nasceria ali, com a escolha do crescimento: na
	// indústria, o recurso do chão decide entre a extrativa e a comum. Ciclo 10: contar só o fundo do tipo mais raso
	// (o poço de petróleo, 1 x 2) dava como livre a sobra estreita entre galpões, e o aviso de "pinte mais área" não saía.
	// A zona de densidade (ciclo 11) olha os prédios da origem no nível em que ela nasce.
	constexpr int32 Kinds = ResourceCount + 1;
	TArray<TArray<FIntPoint>> Shapes;
	Shapes.SetNum(ZoneCount * Kinds);
	for (int32 Zone = 0; Zone < ZoneCount; ++Zone)
	{
		for (const FBuildingType& Type : Data.Buildings.Types)
		{
			if (Type.Zone == Data.Buildings.TypesZone(Zone) && Type.Level == Data.Buildings.MinLevelOf(Zone))
			{
				Shapes[Zone * Kinds + (Type.Resource == INDEX_NONE ? ResourceCount : Type.Resource)].AddUnique(FIntPoint(Type.WidthCells, Type.DepthCells));
			}
		}
	}
	auto Fits = [this](const FZoneCell& Cell, const FIntPoint& Shape)
	{
		for (int32 Column = 0; Column < Shape.X; ++Column)
		{
			for (int32 Row = 0; Row < Shape.Y; ++Row)
			{
				const int32 Found = Zones.FindCell(Cell.Edge, Cell.Side, Cell.Column + Column, Row);
				if (Found == INDEX_NONE || Zones.GetCell(Found).Zone != Cell.Zone || Zones.GetCell(Found).Building != INDEX_NONE)
				{
					return false;
				}
			}
		}
		return true;
	};
	Zones.ForEachCell([&](int32, const FZoneCell& Cell)
	{
		if (!FreeLots.IsValidIndex(Cell.Zone) || Cell.Building != INDEX_NONE || Cell.Depth != 0)
		{
			return;
		}
		int32 Resource = INDEX_NONE;
		if (Data.Zones.Types[Cell.Zone].Role == EZoneRole::Industry)
		{
			Resource = Trade.BestResourceAt(Cell.Center, Data);
			Resource = Resource != INDEX_NONE && Data.Buildings.HasExtractor(Resource) ? Resource : INDEX_NONE;
		}
		for (const FIntPoint& Shape : Shapes[Cell.Zone * Kinds + (Resource == INDEX_NONE ? ResourceCount : Resource)])
		{
			if (Fits(Cell, Shape))
			{
				++FreeLots[Cell.Zone];
				return;
			}
		}
	});
}

void FCitySimulation::AdvanceEducationDays(int32 Days)
{
	if (!FEducationSystem::IsEnabled(Data))
	{
		return;
	}
	const int64 Today = Clock.GetDayIndex();
	for (int32 Day = 1; Day <= Days; ++Day)
	{
		Education.DailyUpdate(Buildings, Zones, Roads, Data, Economy.GetStats(), Economy.GetExtras(), GetHousingTax(), Today + Day);
		// O emprego por nível muda com quem se forma: a decisão do dia seguinte vê o novo.
		Economy.Refresh(Buildings, Roads, Data);
	}
	RefreshServices();
}

int32 FCitySimulation::GetHousingTax() const
{
	const int32 Zone = Data.Zones.Types.IndexOfByPredicate([](const FZoneType& Z) { return Z.Role == EZoneRole::Housing; });
	return Economy.GetTaxes().IsValidIndex(Zone) ? Economy.GetTaxes()[Zone] : Data.Economy.DefaultTax;
}

void FCitySimulation::RefreshPolitics()
{
	Politics.Refresh(Buildings, LandValue, Economy.GetStats(), Economy.GetTaxes(), Economy.GetExtras().Brackets, Data);
	Economy.SetPolicyEffects(Politics.GetEffects());
	Economy.Refresh(Buildings, Roads, Data);
}

void FCitySimulation::GrantPlot(int32 Plot)
{
	if (Plots.IsOwned(Plot))
	{
		return;
	}
	Plots.SetOwned(Plot, true);
	// As faixas que pararam na divisa agora entram no terreno novo.
	Zones.ForceFullSync();
	SyncZones();
	RefreshServices();
	UE_LOG(LogCity, Log, TEXT("Terreno %d comprado: %d de %d"), Plot, Plots.NumOwned(), Plots.Num());
}

void FCitySimulation::BuildConnection()
{
	const int32 Type = Data.Roads.FindType(Data.Trade.ConnectionType);
	if (Type == INDEX_NONE)
	{
		return;
	}
	const double Half = Data.General.MapSizeM() * 0.5 - Data.General.CellSizeM;
	const double End = Data.Trade.ConnectionEndFromCenterM;
	// Do terreno inicial (12.0; o do meio por padrão) até a borda do mapa naquela direção.
	const FVector2D Home = GetHomeCenter();
	// Quatro direções e alguns desvios para os lados: a primeira que o relevo deixa (com ponte, se precisar).
	const FVector2D Directions[4] = { FVector2D(1, 0), FVector2D(0, 1), FVector2D(-1, 0), FVector2D(0, -1) };
	const double Offsets[] = { 0.0, 160.0, -160.0, 320.0, -320.0, 480.0, -480.0 };
	for (const bool bWithTerrain : { true, false })
	{
		for (const double Offset : Offsets)
		{
			for (int32 d = 0; d < 4; ++d)
			{
				const FVector2D Dir = Directions[(d + Data.General.Seed) & 3];
				const FVector2D Side(-Dir.Y, Dir.X);
				const FVector2D Inner = Home + Dir * End + Side * Offset;
				const FVector2D Outer(Dir.X != 0.0 ? Dir.X * Half : Inner.X, Dir.Y != 0.0 ? Dir.Y * Half : Inner.Y);
				// Em pedaços que caibam no comprimento máximo de um trecho.
				const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(Inner, Outer) / (Data.Roads.Rules.MaxLengthM * 0.9)));
				TArray<FRoadPlan> PlansToApply;
				FRoadGraph Trial = Roads;
				bool bOk = true;
				for (int32 i = 0; i < Pieces && bOk; ++i)
				{
					FRoadRequest Request;
					Request.Type = Type;
					Request.From = FMath::Lerp(Inner, Outer, static_cast<double>(i) / Pieces);
					Request.To = FMath::Lerp(Inner, Outer, static_cast<double>(i + 1) / Pieces);
					const FRoadPlan Plan = FRoadPlanner::Plan(Trial, Data, Request, bWithTerrain ? &Terrain : nullptr);
					bOk = Plan.bOk;
					if (bOk)
					{
						FRoadPlanner::Apply(Trial, Data, Plan);
					}
				}
				if (bOk)
				{
					Roads = MoveTemp(Trial);
					Trade.SetConnection(Outer, Inner);
					SyncZones();
					UE_LOG(LogCity, Log, TEXT("Rodovia de fora: de (%.0f, %.0f) até a borda em (%.0f, %.0f)%s"), Inner.X, Inner.Y, Outer.X, Outer.Y,
						bWithTerrain ? TEXT("") : TEXT(", sem conferir o relevo (nenhum caminho passou)"));
					return;
				}
			}
		}
	}
	UE_LOG(LogCity, Warning, TEXT("Rodovia de fora: nenhum caminho deu certo"));
}

const TCHAR* FCitySimulation::FDayProfile::Name(int32 Section)
{
	static const TCHAR* Names[Count] = { TEXT("pedestres"), TEXT("trafego"), TEXT("transporte"), TEXT("servicos"), TEXT("valor_e_niveis"), TEXT("comercio"),
		TEXT("politica"), TEXT("economia"), TEXT("educacao"), TEXT("servicos_de_novo"), TEXT("resto") };
	return Section >= 0 && Section < Count ? Names[Section] : TEXT("?");
}

namespace
{
	/** Soma o tempo desde o último marco na seção e anda o marco. */
	void Lap(double& Mark, double& Into)
	{
		const double Now = FPlatformTime::Seconds();
		Into += (Now - Mark) * 1000.0;
		Mark = Now;
	}
}

void FCitySimulation::Step()
{
	const bool bNewDay = Clock.CompleteStep();
	const FCityStats& Stats = Economy.GetStats();
	Traffic.SetHourOfDay(Clock.GetHourOfDay());
	Weather.Step(Data.Weather, Clock.GetDate().GetMonth());
	Traffic.SetWeatherSpeed(Weather.GetMix(Data.Weather).TrafficSpeed);
	// Pedestres antes: quem está na faixa agora segura os carros neste mesmo passo.
	double Mark = FPlatformTime::Seconds();
	Pedestrians.Step(Clock.GetStepSeconds(), Roads, Buildings, Zones, Data, Traffic, Stats.Residents, Clock.GetHourOfDay());
	Lap(Mark, DayProfile.Ms[FDayProfile::Pedestrians]);
	Traffic.SetCrossingBlocks(Pedestrians.GetBlockedArms(), Pedestrians.GetBlockedMid());
	Traffic.Step(Clock.GetStepSeconds(), Roads, Buildings, Zones, Data, Stats.Employed, Stats.Residents);
	Lap(Mark, DayProfile.Ms[FDayProfile::Traffic]);
	Transit.Step(Clock.GetStepSeconds(), Roads, Buildings, Zones, Data, Traffic);
	Lap(Mark, DayProfile.Ms[FDayProfile::Transit]);
	if (bNewDay)
	{
		UE_LOG(LogCity, Verbose, TEXT("Dia %lld (%s)"), Clock.GetDayIndex(), *Clock.GetDate().ToString(TEXT("%d/%m/%Y")));
		OnNewDay();
		return;
	}
	// As duas fases mais pesadas saem antes da virada: os serviços dois passos antes, o valor do terreno no último
	// passo do dia. Na virada roda o resto, e o dia fica pronto no mesmo passo de antes (quem confere o dia logo
	// depois da virada vê tudo feito).
	const int32 Steps = Data.General.bDayPhases ? Clock.GetStepsPerDay() : 0;
	if (Steps >= DayPhaseCount && DayPhase == 0 && Clock.GetStepInDay() == Steps - 2)
	{
		RunDayPhase(1);
	}
	else if (Steps >= DayPhaseCount && DayPhase == 2 && Clock.GetStepInDay() == Steps - 1)
	{
		RunDayPhase(2);
	}
}

void FCitySimulation::OnNewDay()
{
	// O que não rodou antes da virada (partida que começou no fim do dia, dia curto) roda agora, em ordem.
	DayPhase = DayPhase == 0 ? 1 : DayPhase;
	FinishPendingDay();
}

void FCitySimulation::SettleDay()
{
	for (int32 Guard = 0; DayPhase != 0 && Guard < DayPhaseCount; ++Guard)
	{
		Step();
	}
}

void FCitySimulation::FinishPendingDay()
{
	while (DayPhase > 0)
	{
		RunDayPhase(DayPhase);
	}
}

void FCitySimulation::WriteDayPhase(FArchive& Ar) const
{
	int32 Phase = DayPhase;
	int32 Before = PendingBuildingsBefore;
	Ar << Phase << Before;
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		int32 Displaced = PendingDisplaced[Class];
		Ar << Displaced;
	}
}

void FCitySimulation::RunDayPhase(int32 Phase)
{
	DayPhase = Phase >= DayPhaseCount ? 0 : Phase + 1;
	double Mark = FPlatformTime::Seconds();
	if (Phase == 1)
	{
		// Atendimento do dia, depois os prazos de abandono, depois o crescimento só onde a rede tem folga.
		Economy.SetTrafficEfficiency(Traffic.GetStats().CommuteEfficiency, Traffic.GetStats().ShoppingEfficiency);
		UpdateLockedZones();
		Services.Update(Buildings, Zones, Roads, Data);
		Services.DailyUpdate(Buildings, Zones, Data);
		UpdateFires();
		UpdateTrash();
		Lap(Mark, DayProfile.Ms[FDayProfile::Services]);
		return;
	}
	if (Phase == 2)
	{
		// Poluição, ruído, valor do terreno e níveis, com a cobertura de serviço do dia. Desde o M14 o prédio que
		// sobe de nível pode reconstruir maior (só com demanda da classe e dentro do nível que o marco deixa).
		FLevelRules LevelRules;
		LevelRules.Zones = &Zones;
		LevelRules.MaxLevel = Data.Progression.MaxLevelAt(Progression.GetReached());
		LevelRules.Services = &Services;
		LevelRules.Wards = &Wards;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			LevelRules.ClassDemand[Class] = Economy.GetClassDemand(Class);
		}
		for (int32 Slot = 0; Slot < Traffic.GetSlotCount(); ++Slot)
		{
			if (Traffic.IsAlive(Slot))
			{
				const FDirectedEdge Step = Traffic.GetEdgeOf(Slot);
				const int32 Type = Roads.IsAlive(Step.Edge) ? Roads.GetEdge(Step.Edge).Type : INDEX_NONE;
				const double Speed = Data.Roads.Types.IsValidIndex(Type) ? Data.Roads.Types[Type].SpeedKmh : 40.0;
				LevelRules.NoiseSources.Add({ Traffic.GetView(Slot).XY, Speed / 40.0 });
			}
		}
		LandValue.DailyUpdate(Buildings, Data, Politics.GetEffects().PollutionScale, &LevelRules);
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			PendingDisplaced[Class] = LevelRules.Displaced[Class];
		}
		Lap(Mark, DayProfile.Ms[FDayProfile::LandValue]);
		return;
	}
	if (Phase == 3)
	{
		// Conexões externas (M10) funcionando: somam carga e gente.
		double ExtraTrade = 0.0, ExtraPeople = 0.0;
		Buildings.ForEach([&](int32, const FBuilding& B)
		{
			if (B.IsPublic() && B.bPower && B.bWater && Data.Services.Types.IsValidIndex(B.PublicType))
			{
				ExtraTrade += Data.Services.Types[B.PublicType].TradePerDay;
				ExtraPeople += Data.Services.Types[B.PublicType].MigrationPerDay;
			}
		});
		// Comércio do dia (M8): extrativas tiram do estoque, a indústria consome, a rodovia leva o resto.
		const FCityStats& Stats = Economy.GetStats();
		Trade.DailyUpdate(Buildings, Zones, Roads, Data, Stats.Jobs > 0 ? static_cast<double>(Stats.Employed) / Stats.Jobs : 0.0, ExtraTrade);
		Economy.SetTrade(Trade.GetFigures());
		Lap(Mark, DayProfile.Ms[FDayProfile::Trade]);
		// Lixo sem aterro nem reciclagem (M15): a cidade paga para levar embora.
		Economy.SetGarbageExport(Services.GetGarbage().Exported);
		// Ônibus (M16): a tarifa do dia que fechou e os ônibus rodando entram no mês.
		Transit.OnNewDay();
		Economy.SetTransit(Transit.GetFarePerDay(), Transit.TotalBuses());
		// Pedágio (M18): a média do dia das cabines vai para o mês.
		Traffic.OnNewDay();
		Economy.SetTolls(Traffic.GetTollPerDay());
		// Política do dia (M9): felicidade, aprovação, agitação; os efeitos valem para o crescimento e o mês.
		Politics.DailyUpdate(Buildings, LandValue, Stats, Economy.GetTaxes(), Economy.GetExtras().Brackets, Economy.GetMonthsInRed(), Data);
		Economy.SetPolicyEffects(Politics.GetEffects());
		Lap(Mark, DayProfile.Ms[FDayProfile::Politics]);
		// Migração (M10): vem quem cabe se a cidade é feliz e tem emprego, sai quem não aguenta, tudo pelo limite das conexões.
		{
			const FEconomyConfig& E = Data.Economy;
			const bool bHighway = Trade.HasConnection() && Trade.IsConnectedToRole(Buildings, Zones, Roads, Data, static_cast<int32>(EZoneRole::Housing));
			FMigrationDay Day;
			Day.Capacity = E.NoConnectionMigrationPerDay + (bHighway ? E.HighwayMigrationPerDay : 0.0) + ExtraPeople;
			const double Happy = Politics.GetHappiness();
			const double HappyAttraction = E.MigrationHappyFull <= E.MigrationHappyMin ? 1.0
				: FMath::Clamp((Happy - E.MigrationHappyMin) / (E.MigrationHappyFull - E.MigrationHappyMin), 0.0, 1.0);
			const double Unemployment = Stats.UnemploymentRate();
			Day.Attraction = HappyAttraction * FMath::Clamp((E.MigrationUnemploymentStop - Unemployment) / (E.MigrationUnemploymentStop * 0.5), 0.0, 1.0);
			// Cada classe (M14) vem atrás de vaga para ela: com o desemprego dela no de parar, ela não vem.
			for (int32 Class = 0; Class < CitizenClassCount; ++Class)
			{
				Day.ClassAttraction[Class] = Stats.WorkforceByClass[Class] > 0
					? FMath::Clamp((E.MigrationUnemploymentStop - Stats.UnemploymentRateOf(Class)) / (E.MigrationUnemploymentStop * 0.5), 0.0, 1.0)
					: 1.0;
			}
			const double Unhappy = E.LeaveBelowHappiness > 0.0 ? FMath::Clamp((E.LeaveBelowHappiness - Happy) / E.LeaveBelowHappiness, 0.0, 1.0) : 0.0;
			const double Jobless = FMath::Clamp(Unemployment / E.MigrationUnemploymentStop - 1.0, 0.0, 1.0);
			Day.Leaving = Stats.Residents * E.LeavePerDay * FMath::Max(Unhappy, Jobless);
			Economy.SetMigration(Day);
		}
		// Quem morava num prédio reconstruído (M14) procura outra casa antes de quem chega de fora (11.2): primeiro da
		// classe, depois qualquer uma; sem casa, vai embora.
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			if (PendingDisplaced[Class] > 0)
			{
				Economy.Rehouse(Buildings, Data, Class, PendingDisplaced[Class], TSet<int32>());
			}
			PendingDisplaced[Class] = 0;
		}
		PendingBuildingsBefore = Buildings.Num();
		const FGrowRules Rules = MakeGrowRules();
		const int32 MonthBefore = Economy.GetLastMonth().Year * 12 + Economy.GetLastMonth().Month;
		Economy.DailyUpdate(Buildings, Zones, Roads, Data, Random, Clock.GetDate(), Money,
			[this](const FZoneCell& Front) { return Services.CanGrowAt(Front); }, &Rules);
		// Ciclo 15: o mês fechou, um ponto no histórico dos gráficos.
		const FMonthReport& Closed = Economy.GetLastMonth();
		if (Closed.Month > 0 && Closed.Year * 12 + Closed.Month != MonthBefore)
		{
			FHistorySample Sample;
			Sample.Year = Closed.Year;
			Sample.Month = Closed.Month;
			Sample.Population = Economy.GetStats().Residents;
			Sample.Money = Money;
			Sample.Income = Closed.Income();
			Sample.Expenses = Closed.Expenses();
			Sample.Unemployment = static_cast<float>(Economy.GetStats().UnemploymentRate());
			Sample.Happiness = static_cast<float>(Politics.GetHappiness());
			Sample.Approval = static_cast<float>(Politics.GetApproval());
			const EZoneRole Roles[3] = { EZoneRole::Housing, EZoneRole::Commerce, EZoneRole::Industry };
			for (int32 k = 0; k < 3; ++k)
			{
				const int32 Zone = Data.Zones.Types.IndexOfByPredicate([&](const FZoneType& Z) { return Z.Role == Roles[k]; });
				Sample.Demand[k] = static_cast<float>(Economy.GetDemand(Zone));
			}
			History.Add(Sample);
		}
		Lap(Mark, DayProfile.Ms[FDayProfile::Economy]);
		return;
	}
	// Fase 4: educação, a rede de novo se nasceu prédio, marcos e desbloqueios.
	// Idade e educação (M17): quem chegou ou saiu na migração, vida, escola, formatura, fuga de cérebros e escola privada.
	if (FEducationSystem::IsEnabled(Data))
	{
		Education.DailyUpdate(Buildings, Zones, Roads, Data, Economy.GetStats(), Economy.GetExtras(), GetHousingTax(), Clock.GetDayIndex());
		Politics.SetCemeteryPenalty(Education.GetStats().bCemeteryFull ? Data.Education.NoCemeteryHappiness : 0.0);
		Economy.Refresh(Buildings, Roads, Data);
	}
	Lap(Mark, DayProfile.Ms[FDayProfile::Education]);
	// Prédio que acabou de crescer já aparece com energia e água (sem prédio novo, nada muda).
	if (Buildings.Num() != PendingBuildingsBefore)
	{
		Services.Update(Buildings, Zones, Roads, Data);
	}
	Lap(Mark, DayProfile.Ms[FDayProfile::ServicesAgain]);
	Progression.Update(Economy.GetStats().Residents, Data);
	// Desbloqueio por prédio funcionando (M14): trava liberado.
	Unlocks.DailyUpdate(*this);
	CountFreeLots();
	if (Options.Sandbox.InfiniteMoney())
	{
		Money = SandboxMoney;
	}
	Lap(Mark, DayProfile.Ms[FDayProfile::Rest]);
	LastDayProfile = DayProfile;
	DayProfile = FDayProfile();
}

void FCitySimulation::UpdateTrash()
{
	const FServicesConfig& S = Data.Services;
	if (S.TrashDaysToDirty <= 0)
	{
		return;
	}
	const int32 GarbageKind = static_cast<int32>(EServiceKind::Garbage);
	TArray<TPair<int32, int32>> Changes;
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (B.IsPublic() || B.bAbandoned)
		{
			return;
		}
		const int32 Days = B.HasCoverage(GarbageKind) ? 0 : FMath::Min(B.TrashDays + 1, S.TrashDaysToDirty * 2);
		if (Days != B.TrashDays)
		{
			Changes.Add({ Index, Days });
		}
	});
	for (const TPair<int32, int32>& Change : Changes)
	{
		Buildings.SetTrashDays(Change.Key, Change.Value);
	}
}

double FCitySimulation::TrashDirtOf(const FBuilding& Building) const
{
	return LandValue.TrashDirt(Building, Data);
}

void FCitySimulation::UpdateFires()
{
	const FServicesConfig& S = Data.Services;
	FireDay = FFireDay();
	if (S.FireChanceUncovered <= 0.0 && S.FireChanceCovered <= 0.0)
	{
		return;
	}
	const int32 FireKind = static_cast<int32>(EServiceKind::Fire);
	// Primeiro o fogo que já existe: com bombeiro apaga; sem, anda um dia, passa para os vizinhos e, no fim, derruba.
	TArray<int32> Burning;
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (B.FireDays > 0)
		{
			Burning.Add(Index);
		}
	});
	TArray<FVector2D> Spreading;
	TArray<int32> Down;
	for (const int32 Index : Burning)
	{
		const FBuilding& B = Buildings.Get(Index);
		if (B.HasCoverage(FireKind))
		{
			Buildings.SetFireDays(Index, 0);
			++FireDay.PutOut;
			continue;
		}
		Spreading.Add(B.Center);
		if (B.FireDays >= S.FireDaysToBurn)
		{
			Down.Add(Index);
		}
		else
		{
			Buildings.SetFireDays(Index, B.FireDays + 1);
		}
	}
	for (const int32 Index : Down)
	{
		UE_LOG(LogCity, Log, TEXT("Incêndio: o prédio %d em (%.0f, %.0f) queimou até o chão"), Index, Buildings.Get(Index).Center.X, Buildings.Get(Index).Center.Y);
		Buildings.Remove(Index, Zones);
		++FireDay.BurnedDown;
	}
	if (GetPopulation() < S.FireMinPopulation)
	{
		Buildings.ForEach([&](int32, const FBuilding& B) { FireDay.Burning += B.FireDays > 0 ? 1 : 0; });
		return;
	}
	// Fogo novo: a chance do dia (menor com bombeiro) e a de passar de um vizinho que queima sem bombeiro. O sorteio
	// é próprio (semente do mundo e dia): usar o da simulação mudava onde as casas nascem, e o Difícil, que vive no
	// limite, mudava inteiro por causa disso (ciclo 7).
	FRandomStream FireRandom(static_cast<int32>(HashCombineFast(GetTypeHash(Options.Seed), GetTypeHash(Clock.GetDayIndex()))));
	TArray<int32> Ignite;
	const double SpreadSq = S.FireSpreadM * S.FireSpreadM;
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (B.IsPublic() || B.bAbandoned || B.FireDays > 0)
		{
			return;
		}
		double Chance = B.HasCoverage(FireKind) ? S.FireChanceCovered : S.FireChanceUncovered;
		for (const FVector2D& Source : Spreading)
		{
			if (FVector2D::DistSquared(Source, B.Center) <= SpreadSq)
			{
				Chance = 1.0 - (1.0 - Chance) * (1.0 - S.FireSpreadChance);
			}
		}
		if (FireRandom.FRand() < Chance)
		{
			Ignite.Add(Index);
		}
	});
	for (const int32 Index : Ignite)
	{
		Buildings.SetFireDays(Index, 1);
		++FireDay.Started;
	}
	Buildings.ForEach([&](int32, const FBuilding& B) { FireDay.Burning += B.FireDays > 0 ? 1 : 0; });
}

bool FCitySimulation::SandboxWeather(int32 State)
{
	return Options.Sandbox.WeatherControl() && Weather.Force(Data.Weather, State);
}

bool FCitySimulation::SandboxHourOffset(double Hours)
{
	if (!Options.Sandbox.WeatherControl())
	{
		return false;
	}
	Options.Sandbox.HourOffset = FMath::Fmod(Hours + 240.0, 24.0);
	Clock.SetHourOffset(Options.Sandbox.HourOffset);
	return true;
}

TArray<int32> FCitySimulation::ReachPopulation(int64 Population)
{
	return Progression.Update(Population, Data);
}

int32 FCitySimulation::PickClassAt(int32 Zone, const FVector2D& PointM, bool bInCondo)
{
	// Peso de cada classe: a demanda dela (com um piso, para nenhuma sumir de vez) vezes e^nota do lugar.
	double Weights[CitizenClassCount];
	double Total = 0.0;
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		const bool bHasType = Data.Buildings.MaxLevelOf(Zone, Class) > 0;
		// Condomínio (M18): dentro dele só nasce casa de média e alta.
		const bool bBarred = Class == 0 && bInCondo && Data.Buildings.MaxLevelOf(Zone, 1) > 0;
		Weights[Class] = bHasType && !bBarred ? FMath::Max(Economy.GetClassDemand(Class), 0.05) * FMath::Exp(LandValue.ClassScore(Class, PointM, Data)) : 0.0;
		Total += Weights[Class];
	}
	if (Total <= 0.0)
	{
		return INDEX_NONE;
	}
	double Roll = Random.GetFraction() * Total;
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		Roll -= Weights[Class];
		if (Roll <= 0.0 && Weights[Class] > 0.0)
		{
			return Class;
		}
	}
	return CitizenClassCount - 1;
}

FGrowRules FCitySimulation::MakeGrowRules()
{
	FGrowRules Rules;
	Rules.PickClass = [this](int32 Zone, const FZoneCell& Front)
	{
		// O lote vai da frente até o fundo e para os lados: se qualquer pedaço dele cai num condomínio, conta como dentro
		// (a casa é do condomínio pelo centro, e o centro de um lote fundo fica longe da célula da frente).
		bool bInCondo = false;
		if (Condos.Count() > 0)
		{
			const double Cell = Data.General.CellSizeM;
			for (int32 Depth = 0; Depth < Data.Zones.MaxDepthCells * 2 && !bInCondo; ++Depth)
			{
				for (int32 Side = -2; Side <= 2 && !bInCondo; ++Side)
				{
					bInCondo = Condos.Find(Front.Center + Front.Right * (Depth * Cell * 0.5) + Front.Forward * (Side * Cell * 0.5)) != INDEX_NONE;
				}
			}
		}
		return PickClassAt(Zone, Front.Center, bInCondo);
	};
	Rules.BirthLevel = [this](int32 Zone, int32 Class) { return Data.Buildings.BirthLevel(Zone, Class, Progression.GetReached()); };
	Rules.ValueAt = [this](const FVector2D& Point) { return LandValue.ValueAt(Point); };
	// Comércio (M15): o tipo pesa pelos clientes das classes dele a até o alcance do comércio, cai com o mesmo tipo
	// já perto e só nasce na avenida se pedir. Os tipos já perto são contados uma vez, para o dia todo.
	const double ClientRadius = Data.Economy.CommerceClientRadiusM;
	TSharedRef<TMap<int32, TArray<FVector2D>>> SameType = MakeShared<TMap<int32, TArray<FVector2D>>>();
	Buildings.ForEach([this, &SameType](int32, const FBuilding& B)
	{
		if (!B.IsPublic() && Data.Zones.Types.IsValidIndex(B.Zone) && Data.Zones.Types[B.Zone].Role == EZoneRole::Commerce)
		{
			SameType->FindOrAdd(B.Type).Add(B.Center);
		}
	});
	// Espalhamento (11.2): quanto da célula de 64 m em volta já está ocupado (1 vazia, perto de 0 densa).
	auto Sparse = [this](const FVector2D& Point)
	{
		const int32 Cell = LandValue.CellOf(Point);
		double People = LandValue.GetIndustryJobs(Cell) + LandValue.GetCommerceJobs(Cell);
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			People += LandValue.GetResidents(Cell, Class);
		}
		return Data.Economy.SpreadDensityHalf / (Data.Economy.SpreadDensityHalf + People);
	};
	if (Data.Economy.SpreadDensityHalf > 0.0)
	{
		Rules.FrontWeight = [Sparse](const FZoneCell& Front) { return Sparse(Front.Center); };
	}
	Rules.HasRoom = [this](const FZoneCell& Front, int32 Type)
	{
		return Services.HasRoomAt(Front, FCityServices::ConsumptionOf(Data.Buildings.Types[Type], Data.Services));
	};
	Rules.OnPlaced = [this](const FZoneCell& Front, int32 Type)
	{
		Services.Consume(Front, FCityServices::ConsumptionOf(Data.Buildings.Types[Type], Data.Services));
	};
	Rules.TypeWeight = [this, ClientRadius, SameType, Sparse](int32 TypeIndex, const FZoneCell& Front) -> double
	{
		const FBuildingType& Type = Data.Buildings.Types[TypeIndex];
		if (!Data.Zones.Types.IsValidIndex(Type.Zone) || Data.Zones.Types[Type.Zone].Role != EZoneRole::Commerce)
		{
			// Moradia rala na borda: onde a cidade ainda é vazia, o tipo de mais domicílios pesa menos.
			if (Type.Households > 0 && Data.Economy.SpreadDensityHalf > 0.0 && Data.Economy.EdgePenaltyPerHousehold > 0.0)
			{
				return 1.0 / (1.0 + Type.Households * Data.Economy.EdgePenaltyPerHousehold * Sparse(Front.Center));
			}
			return 1.0;
		}
		if (Type.bNeedsAvenue)
		{
			const int32 RoadType = Roads.IsAlive(Front.Edge) ? Roads.GetEdge(Front.Edge).Type : INDEX_NONE;
			if (!Data.Roads.Types.IsValidIndex(RoadType) || Data.Roads.Types[RoadType].SpeedKmh < Data.Economy.CommerceAvenueKmh)
			{
				return 0.0;
			}
		}
		double ByClass[CitizenClassCount];
		LandValue.ResidentsNear(Front.Center, ClientRadius, ByClass);
		double Clients = 0.0, People = 0.0, Cars = 0.0;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			Clients += (Type.ClientMask & (1u << Class)) ? ByClass[Class] : 0.0;
			People += ByClass[Class];
			Cars += ByClass[Class] * Data.Economy.Classes[Class].CarShare;
		}
		if (Type.bNeedsCar)
		{
			Clients = Cars;
		}
		int32 Near = 0;
		if (const TArray<FVector2D>* Same = SameType->Find(TypeIndex))
		{
			for (const FVector2D& Other : *Same)
			{
				Near += FVector2D::DistSquared(Other, Front.Center) < FMath::Square(ClientRadius * 0.5) ? 1 : 0;
			}
		}
		// Um pouco de peso mesmo sem cliente, para a primeira loja de uma zona nova nascer.
		return (Clients + 1.0) / (1.0 + Near * Data.Economy.CommerceSameTypePenalty);
	};
	return Rules;
}

void FCitySimulation::RefreshServices()
{
	UpdateLockedZones();
	Services.Update(Buildings, Zones, Roads, Data);
	LandValue.RefreshValues(Buildings, Data);
	Economy.Refresh(Buildings, Roads, Data);
	Progression.Update(Economy.GetStats().Residents, Data);
	CountFreeLots();
}

void FCitySimulation::SyncZones()
{
	TArray<FRemovedZoneCell> Removed;
	Zones.SyncWithRoads(Roads, Data, Removed);
	Buildings.Relink(Zones, Removed);
}

void FCitySimulation::Enqueue(TUniquePtr<FCityCommand> Command)
{
	if (Command.IsValid())
	{
		Pending.Add(MoveTemp(Command));
	}
}

FCommandResult FCitySimulation::Preview(const FCityCommand& Command) const
{
	if (Economy.IsBankrupt() && !Command.AllowedWhenBankrupt())
	{
		return FCommandResult::Fail(LOCTEXT("Faliu", "a cidade faliu; carregue um save para continuar"));
	}
	FCommandResult Result = Command.Validate(*this);
	if (Result.bOk && Result.Cost > 0 && Result.Cost > Money && !Options.Sandbox.InfiniteMoney())
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("SemDinheiro", "dinheiro insuficiente (custa {0}, caixa {1})"), QuadraText::Number(Result.Cost), QuadraText::Number(Money)));
	}
	return Result;
}

void FCitySimulation::ApplyPendingCommands()
{
	if (Pending.Num() == 0)
	{
		SyncZones();
		return;
	}
	// Um comando pode enfileirar outro; o novo fica para a próxima fronteira.
	TArray<TUniquePtr<FCityCommand>> Batch = MoveTemp(Pending);
	Pending.Reset();
	for (const TUniquePtr<FCityCommand>& Command : Batch)
	{
		const FCommandResult Result = Preview(*Command);
		if (!Result.bOk)
		{
			++RejectedCount;
			LogCommand(false, FString::Printf(TEXT("%s: recusado, %s"), *Command->Describe(), *Result.Reason.ToString()));
			continue;
		}
		if (!Options.Sandbox.InfiniteMoney())
		{
			Money -= Result.Cost;
		}
		Command->Apply(*this);
		++AppliedCount;
		LogCommand(true, Result.Cost > 0
			? FString::Printf(TEXT("%s: feito, custou %lld"), *Command->Describe(), Result.Cost)
			: FString::Printf(TEXT("%s: feito"), *Command->Describe()));
		// O próximo comando do lote (pintar zona logo depois de uma estrada) já vê as faixas novas.
		SyncZones();
	}
	// Atendimento, população, demanda e projeção do mês em dia com o que acabou de mudar.
	RefreshServices();
}

void FCitySimulation::LogCommand(bool bOk, const FString& Text)
{
	if (bOk)
	{
		UE_LOG(LogCity, Log, TEXT("Comando no passo %lld: %s"), Clock.GetStepIndex(), *Text);
	}
	else
	{
		UE_LOG(LogCity, Warning, TEXT("Comando no passo %lld: %s"), Clock.GetStepIndex(), *Text);
	}
	if (RecentCommands.Num() >= RecentCommandLimit)
	{
		RecentCommands.RemoveAt(0);
	}
	RecentCommands.Add({ Clock.GetStepIndex(), bOk, Text });
}

void FCitySimulation::AddMoney(int64 Amount)
{
	constexpr int64 Limit = 1000000000000000LL;
	Money = FMath::Clamp(Money + Amount, -Limit, Limit);
}

TSharedRef<FJsonObject> FCitySimulation::DumpState() const
{
	TSharedRef<FJsonObject> State = MakeShared<FJsonObject>();
	State->SetNumberField(TEXT("passo"), static_cast<double>(Clock.GetStepIndex()));
	State->SetNumberField(TEXT("dia"), static_cast<double>(Clock.GetDayIndex()));
	State->SetNumberField(TEXT("passo_no_dia"), Clock.GetStepInDay());
	State->SetStringField(TEXT("data"), Clock.GetDate().ToString(TEXT("%Y-%m-%d")));
	State->SetStringField(TEXT("velocidade"), Clock.GetSpeedCount() > 0 ? Clock.GetSpeed(Clock.GetSpeedIndex()).Id : FString());
	State->SetBoolField(TEXT("atrasada"), Clock.IsLagging());
	State->SetNumberField(TEXT("passos_descartados"), static_cast<double>(Clock.GetDroppedStepsTotal()));
	State->SetNumberField(TEXT("dinheiro"), static_cast<double>(Money));
	State->SetNumberField(TEXT("populacao"), static_cast<double>(GetPopulation()));
	State->SetNumberField(TEXT("semente_atual"), Random.GetCurrentSeed());
	State->SetNumberField(TEXT("comandos_pendentes"), Pending.Num());
	State->SetNumberField(TEXT("comandos_aplicados"), static_cast<double>(AppliedCount));
	State->SetNumberField(TEXT("comandos_recusados"), static_cast<double>(RejectedCount));
	TSharedRef<FJsonObject> RoadState = MakeShared<FJsonObject>();
	RoadState->SetNumberField(TEXT("nos"), Roads.NumNodes());
	RoadState->SetNumberField(TEXT("trechos"), Roads.NumEdges());
	RoadState->SetNumberField(TEXT("km"), Roads.TotalLength() / 1000.0);
	RoadState->SetNumberField(TEXT("versao"), static_cast<double>(Roads.GetVersion()));
	State->SetObjectField(TEXT("estradas"), RoadState);
	TSharedRef<FJsonObject> ZoneState = MakeShared<FJsonObject>();
	ZoneState->SetNumberField(TEXT("celulas"), Zones.NumCells());
	ZoneState->SetNumberField(TEXT("predios"), Buildings.Num());
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
		One->SetNumberField(TEXT("celulas"), Zones.CountZoned(Zone));
		One->SetNumberField(TEXT("predios"), Buildings.CountInZone(Zone));
		ZoneState->SetObjectField(Data.Zones.Types[Zone].Id, One);
	}
	State->SetObjectField(TEXT("zonas"), ZoneState);

	const FCityStats& Stats = Economy.GetStats();
	TSharedRef<FJsonObject> EconomyState = MakeShared<FJsonObject>();
	EconomyState->SetNumberField(TEXT("moradores"), static_cast<double>(Stats.Residents));
	EconomyState->SetNumberField(TEXT("capacidade_moradia"), static_cast<double>(Stats.HousingCapacity));
	EconomyState->SetNumberField(TEXT("forca_de_trabalho"), static_cast<double>(Stats.Workforce));
	EconomyState->SetNumberField(TEXT("vagas"), static_cast<double>(Stats.Jobs));
	EconomyState->SetNumberField(TEXT("empregados"), static_cast<double>(Stats.Employed));
	EconomyState->SetNumberField(TEXT("desempregados"), static_cast<double>(Stats.Unemployed));
	TSharedRef<FJsonObject> DemandState = MakeShared<FJsonObject>();
	TSharedRef<FJsonObject> TaxState = MakeShared<FJsonObject>();
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		DemandState->SetNumberField(Data.Zones.Types[Zone].Id, Economy.GetDemand(Zone));
		TaxState->SetNumberField(Data.Zones.Types[Zone].Id, Economy.GetTax(Zone));
	}
	EconomyState->SetObjectField(TEXT("demanda"), DemandState);
	EconomyState->SetObjectField(TEXT("impostos"), TaxState);
	EconomyState->SetNumberField(TEXT("receita_mes_projetada"), static_cast<double>(Economy.GetProjection().Income()));
	EconomyState->SetNumberField(TEXT("manutencao_servicos_mes"), static_cast<double>(Economy.GetProjection().ServiceUpkeep));
	EconomyState->SetNumberField(TEXT("perdido_no_transito_mes"), static_cast<double>(Economy.GetProjection().TrafficLoss));
	EconomyState->SetNumberField(TEXT("despesa_mes_projetada"), static_cast<double>(Economy.GetProjection().Expenses()));
	EconomyState->SetNumberField(TEXT("saldo_ultimo_mes"), static_cast<double>(Economy.GetLastMonth().Balance()));
	EconomyState->SetNumberField(TEXT("meses_no_vermelho"), Economy.GetMonthsInRed());
	EconomyState->SetBoolField(TEXT("faliu"), Economy.IsBankrupt());
	State->SetObjectField(TEXT("economia"), EconomyState);

	TSharedRef<FJsonObject> ServiceState = MakeShared<FJsonObject>();
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		const FServiceTotals& Totals = Services.GetTotals(static_cast<EServiceKind>(Kind));
		TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
		One->SetNumberField(TEXT("predios"), Totals.Providers);
		One->SetNumberField(TEXT("capacidade"), Totals.Capacity);
		One->SetNumberField(TEXT("usado"), Totals.Used);
		One->SetNumberField(TEXT("pedido"), Totals.Demand);
		One->SetNumberField(TEXT("atendidos"), Totals.Served);
		One->SetNumberField(TEXT("sem_atendimento"), Totals.Unserved);
		ServiceState->SetObjectField(ServiceKindId(static_cast<EServiceKind>(Kind)), One);
	}
	ServiceState->SetNumberField(TEXT("abandonados"), Services.GetAbandoned());
	ServiceState->SetNumberField(TEXT("redes"), Services.NumComponents());
	State->SetObjectField(TEXT("servicos"), ServiceState);

	const FTrafficStats& T = Traffic.GetStats();
	TSharedRef<FJsonObject> TrafficState = MakeShared<FJsonObject>();
	TrafficState->SetNumberField(TEXT("veiculos"), T.Vehicles);
	TrafficState->SetNumberField(TEXT("velocidade_media_kmh"), T.MeanSpeedKmh);
	TrafficState->SetNumberField(TEXT("viagens_criadas"), static_cast<double>(T.Spawned));
	TrafficState->SetNumberField(TEXT("chegaram"), static_cast<double>(T.Arrived));
	TrafficState->SetNumberField(TEXT("atrasadas"), static_cast<double>(T.Late));
	TrafficState->SetNumberField(TEXT("desistiram"), static_cast<double>(T.GaveUp));
	TrafficState->SetNumberField(TEXT("sem_caminho"), static_cast<double>(T.NoRoute));
	TrafficState->SetNumberField(TEXT("tirados_pela_obra"), static_cast<double>(T.Removed));
	TrafficState->SetNumberField(TEXT("passagens_em_cruzamento"), static_cast<double>(T.NodePasses));
	TrafficState->SetNumberField(TEXT("cache_acertos"), static_cast<double>(T.CacheHits));
	TrafficState->SetNumberField(TEXT("cache_erros"), static_cast<double>(T.CacheMisses));
	TrafficState->SetNumberField(TEXT("eficiencia_trabalho"), T.CommuteEfficiency);
	TrafficState->SetNumberField(TEXT("eficiencia_compras"), T.ShoppingEfficiency);
	State->SetObjectField(TEXT("trafego"), TrafficState);

	TSharedRef<FJsonObject> ProgressState = MakeShared<FJsonObject>();
	const int32 Reached = Progression.GetReached();
	ProgressState->SetStringField(TEXT("marco"), Data.Progression.Milestones.IsValidIndex(Reached) ? Data.Progression.Milestones[Reached].Id : FString());
	ProgressState->SetNumberField(TEXT("maior_populacao"), static_cast<double>(Progression.GetBestPopulation()));
	const int32 Next = Progression.GetNext(Data);
	ProgressState->SetStringField(TEXT("proximo"), Next != INDEX_NONE ? Data.Progression.Milestones[Next].Id : FString());
	State->SetObjectField(TEXT("progressao"), ProgressState);

	TSharedRef<FJsonObject> LandState = MakeShared<FJsonObject>();
	LandState->SetNumberField(TEXT("celulas_por_lado"), LandValue.GetSize());
	LandState->SetNumberField(TEXT("poluicao_maxima"), LandValue.GetMaxPollution());
	LandState->SetNumberField(TEXT("subiram_de_nivel"), static_cast<double>(LandValue.GetLevelUps()));
	LandState->SetNumberField(TEXT("desceram_de_nivel"), static_cast<double>(LandValue.GetLevelDowns()));
	TArray<int32> PerLevel;
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (!Building.IsPublic())
		{
			const int32 Level = Data.Buildings.Types[Building.Type].Level;
			PerLevel.SetNumZeroed(FMath::Max(PerLevel.Num(), Level + 1));
			++PerLevel[Level];
		}
	});
	TSharedRef<FJsonObject> LevelState = MakeShared<FJsonObject>();
	for (int32 Level = 1; Level < PerLevel.Num(); ++Level)
	{
		LevelState->SetNumberField(FString::FromInt(Level), PerLevel[Level]);
	}
	LandState->SetObjectField(TEXT("predios_por_nivel"), LevelState);
	State->SetObjectField(TEXT("terreno"), LandState);

	TSharedRef<FJsonObject> PlotState = MakeShared<FJsonObject>();
	PlotState->SetNumberField(TEXT("lado"), Plots.GetSide());
	PlotState->SetNumberField(TEXT("comprados"), Plots.NumOwned());
	PlotState->SetNumberField(TEXT("permitidos"), GetPlotsAllowed());
	PlotState->SetNumberField(TEXT("preco_do_proximo"), static_cast<double>(Plots.NextPrice(Data.Plots)));
	State->SetObjectField(TEXT("terrenos"), PlotState);

	const FTradeFigures& F = Trade.GetFigures();
	TSharedRef<FJsonObject> TradeState = MakeShared<FJsonObject>();
	TradeState->SetBoolField(TEXT("rodovia"), Trade.HasConnection());
	TradeState->SetBoolField(TEXT("ligada_na_industria"), F.bConnected);
	TradeState->SetNumberField(TEXT("extrativas"), F.Extractors);
	TradeState->SetNumberField(TEXT("esgotadas"), F.Depleted);
	TradeState->SetNumberField(TEXT("produzido_dia"), FTradeFigures::Sum(F.Produced));
	TradeState->SetNumberField(TEXT("insumo_dia"), FTradeFigures::Sum(F.Demand));
	TradeState->SetNumberField(TEXT("importado_dia"), FTradeFigures::Sum(F.Imported));
	TradeState->SetNumberField(TEXT("exportado_dia"), FTradeFigures::Sum(F.Exported));
	TradeState->SetNumberField(TEXT("parado_dia"), FTradeFigures::Sum(F.Stuck));
	TradeState->SetNumberField(TEXT("insumo_atendido"), F.Satisfaction);
	const FMigrationDay& M = Economy.GetMigration();
	TradeState->SetNumberField(TEXT("migracao_capacidade"), M.Capacity >= 1e12 ? -1.0 : M.Capacity);
	TradeState->SetNumberField(TEXT("migracao_atracao"), M.Attraction);
	TradeState->SetNumberField(TEXT("chegaram_hoje"), M.Arrived);
	TradeState->SetNumberField(TEXT("sairam_hoje"), M.Left);
	State->SetObjectField(TEXT("comercio"), TradeState);

	TSharedRef<FJsonObject> PoliticsState = MakeShared<FJsonObject>();
	PoliticsState->SetStringField(TEXT("governo"), Data.Politics.Governments.IsValidIndex(Politics.GetGovernment()) ? Data.Politics.Governments[Politics.GetGovernment()].Id : FString());
	PoliticsState->SetNumberField(TEXT("felicidade"), Politics.GetHappiness());
	PoliticsState->SetNumberField(TEXT("aprovacao"), Politics.GetApproval());
	PoliticsState->SetNumberField(TEXT("aprovacao_alvo"), Politics.GetApprovalTarget());
	PoliticsState->SetNumberField(TEXT("agitacao"), Politics.GetUnrest());
	PoliticsState->SetNumberField(TEXT("degrau"), Politics.GetStage());
	PoliticsState->SetNumberField(TEXT("risco_de_golpe"), Politics.GetCoupRisk());
	PoliticsState->SetNumberField(TEXT("exercito_nivel"), Politics.GetArmyLevel());
	PoliticsState->SetNumberField(TEXT("exercito_forca"), Politics.GetArmyStrength());
	PoliticsState->SetBoolField(TEXT("fim_de_jogo"), IsGameOver());
	TArray<TSharedPtr<FJsonValue>> ActivePolicies;
	for (int32 i = 0; i < Data.Politics.Policies.Num(); ++i)
	{
		if (Politics.IsPolicyActive(i))
		{
			ActivePolicies.Add(MakeShared<FJsonValueString>(Data.Politics.Policies[i].Id));
		}
	}
	PoliticsState->SetArrayField(TEXT("politicas"), ActivePolicies);
	State->SetObjectField(TEXT("politica"), PoliticsState);

	State->SetStringField(TEXT("hash"), FString::Printf(TEXT("%08x"), ComputeStateHash()));
	return State;
}

uint32 FCitySimulation::ComputeStateHash() const
{
	// O grafo entra no hash mesmo sem ir para o save ainda (o save completo é do M7).
	TArray<uint8> RoadBytes;
	FMemoryWriter Writer(RoadBytes);
	Roads.WriteState(Writer);
	Zones.WriteState(Writer);
	Buildings.WriteState(Writer);
	Economy.WriteState(Writer);
	Traffic.WriteState(Writer);
	Pedestrians.WriteState(Writer);
	LandValue.WriteState(Writer);
	Progression.WriteState(Writer);
	Unlocks.WriteState(Writer);
	return HashCombine(QuadraSave::HashState(*this), FCrc::MemCrc32(RoadBytes.GetData(), RoadBytes.Num()));
}

void FCitySimulation::PrepareEmpty(FLoadedCity& Out) const
{
	Out.Roads.Reset(Data.Roads.Rules.IndexCellM, Data.Roads.Rules.CurveSampleM);
	Out.Zones.Reset(Data.General.CellSizeM);
	Out.bTerrain = false;
	Out.bPlots = false;
	Out.bTrade = false;
	Out.bPolitics = false;
	Out.bWeather = false;
	Out.Buildings.Reset();
	Out.Economy.Reset(Data, Clock.GetDate());
	Out.Traffic.Reset(Data.General.Seed);
	Out.Transit.Reset();
	Out.bTransit = false;
	Out.Education.Reset();
	Out.bEducation = false;
	Out.Condos.Reset();
	Out.bCondos = false;
	Out.History.Reset();
	Out.bHistory = false;
	Out.Wards.Reset();
	Out.bWards = false;
	Out.DayPhase = 0;
	Out.PendingBuildingsBefore = 0;
	FMemory::Memzero(Out.PendingDisplaced);
	Out.Pedestrians.Reset(Data.General.Seed);
	Out.bPedestrians = false;
	Out.LandValue.Reset(Data);
	Out.Progression.Reset();
	Out.Unlocks.Reset();
	Out.bUnlocks = false;
	Out.bEconomy = false;
}

void FCitySimulation::RestoreLoaded(FLoadedCity& City)
{
	// As opções do mundo vêm do save (11.3); save de antes, Normal e carreira com a semente dele.
	if (City.bWorld)
	{
		Options = City.World;
	}
	else
	{
		Options = FWorldOptions::Defaults(BaseData);
		Options.Seed = City.Seed;
	}
	Data = BaseData;
	Options.ApplyTo(Data);
	Clock.Configure(Data.General);
	Clock.SetHourOffset(Options.Sandbox.WeatherControl() ? Options.Sandbox.HourOffset : 0.0);
	Clock.RestoreProgress(City.StepIndex, City.DayIndex, City.StepInDay, City.SpeedIndex);
	Money = City.Money;
	Random.Initialize(City.Seed);
	Roads = MoveTemp(City.Roads);
	Zones = MoveTemp(City.Zones);
	Buildings = MoveTemp(City.Buildings);
	Buildings.FillMissingClasses(Data);
	Traffic = MoveTemp(City.Traffic);
	if (City.bTransit)
	{
		Transit = MoveTemp(City.Transit);
	}
	else
	{
		Transit.Reset();
	}
	if (City.bEducation)
	{
		Education = MoveTemp(City.Education);
	}
	else
	{
		Education.Reset();
	}
	if (City.bCondos)
	{
		Condos = MoveTemp(City.Condos);
	}
	else
	{
		Condos.Reset();
	}
	if (City.bHistory)
	{
		History = MoveTemp(City.History);
	}
	else
	{
		History.Reset();
	}
	if (City.bWards)
	{
		Wards = MoveTemp(City.Wards);
	}
	else
	{
		Wards.Reset();
	}
	DayPhase = FMath::Clamp(City.DayPhase, 0, DayPhaseCount);
	PendingBuildingsBefore = City.PendingBuildingsBefore;
	FMemory::Memcpy(PendingDisplaced, City.PendingDisplaced, sizeof(PendingDisplaced));
	if (City.bPedestrians)
	{
		Pedestrians = MoveTemp(City.Pedestrians);
	}
	else
	{
		Pedestrians.Reset(Data.General.Seed);
	}
	LandValue = MoveTemp(City.LandValue);
	Progression = MoveTemp(City.Progression);
	// Save de antes do M14: marco e população já vêm da progressão; o travado por prédio volta no próximo dia.
	Unlocks = City.bUnlocks ? MoveTemp(City.Unlocks) : FUnlocks();
	if (City.bPlots)
	{
		Plots = MoveTemp(City.Plots);
		Plots.SetHomePlot(Options.StartPlot);
	}
	else
	{
		// Save de antes do M8: a cidade já podia estar em qualquer lugar, então o mapa todo fica dela.
		Plots.Reset(Data.Plots, Data.General, City.Seed, Options.StartPlot);
		for (int32 Plot = 0; Plot < Plots.Num(); ++Plot)
		{
			Plots.SetOwned(Plot, true);
		}
	}
	if (City.bTerrain)
	{
		Terrain = MoveTemp(City.Terrain);
		Terrain.RebuildDerived(Data.Terrain);
	}
	else
	{
		// Save de antes do relevo: o mapa sai da semente do save.
		Terrain.Generate(Data.Terrain, Data.General, City.Seed, Plots.MakeRegions(Data.Plots));
	}
	if (City.bTrade)
	{
		Trade = MoveTemp(City.Trade);
	}
	else
	{
		Trade.Reset(Data, Terrain);
	}
	if (City.bPolitics)
	{
		Politics = MoveTemp(City.Politics);
	}
	else
	{
		Politics.Reset(Data);
	}
	if (City.bWeather)
	{
		Weather = MoveTemp(City.Weather);
	}
	else
	{
		Weather.Reset(Data.Weather, City.Seed);
	}
	LinkParts();
	if (City.bEconomy)
	{
		Economy = MoveTemp(City.Economy);
	}
	else
	{
		Economy.Reset(Data, Clock.GetDate());
	}
	// A economia lida não sabe da educação (ponteiro): liga de novo.
	LinkParts();
	// P5 (01/11/2026): a zona de densidade usa o imposto da origem (saves da 12.6 à 12.13 podiam ter outro).
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		if (Data.Buildings.TypesZone(Zone) != Zone)
		{
			Economy.SetTax(Zone, Economy.GetTax(Data.Buildings.TypesZone(Zone)));
		}
	}
	// As faixas e as rotas lidas já valem para o grafo lido: nada de refazer (a cidade seguiria outro caminho).
	Zones.MarkSyncedWith(Roads);
	Traffic.MarkSyncedWith(Roads);
	Pending.Reset();
	// O que sai do resto: números da economia e a grade do mapa. Energia, água e valor de cada prédio
	// vieram no save do jeito que o dia deixou; recalcular agora mudaria a cidade.
	Economy.Refresh(Buildings, Roads, Data);
	LandValue.RefreshGrid(Buildings, Data);
	// P1: save gravado no meio das fases do dia (o do jogo nunca é: ele chama SettleDay). A rede não vai no save;
	// sem refazê-la, a fase seguinte leria a rede vazia da partida anterior.
	if (DayPhase >= 2)
	{
		Services.Update(Buildings, Zones, Roads, Data);
	}
	// A grade de felicidade não vai no save: sai dos prédios, como a do valor.
	Politics.RebuildGrid(Buildings, LandValue, Economy.GetStats(), Economy.GetTaxes(), Economy.GetExtras().Brackets, Data);
	CountFreeLots();
}

#undef LOCTEXT_NAMESPACE
