#include "QuadraTools.h"
#include "QuadraCitySubsystem.h"
#include "QuadraFormat.h"
#include "QuadraSimLog.h"
#include "RoadCommands.h"
#include "RoadPlanner.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

namespace
{
	/** Folga além da meia largura para o mouse "pegar" uma estrada (metros). */
	constexpr double PickSlackM = 2.0;

	FString CellText(const FQuadraCursor& Cursor)
	{
		if (!Cursor.bOnGround || !Cursor.bInsideMap)
		{
			return TEXT("fora do mapa");
		}
		return FString::Printf(TEXT("célula %d, %d"), Cursor.Cell.X, Cursor.Cell.Y);
	}

	FString MoneyText(const UQuadraCitySubsystem& City, int64 Amount)
	{
		return QuadraFormat::Money(Amount, City.GetSim().GetData().General.Currency);
	}

	/** Estrada sob o cursor (com folga da largura dela). */
	FRoadEdgeId PickRoad(const UQuadraCitySubsystem& City, const FQuadraCursor& Cursor)
	{
		if (!Cursor.bOnGround)
		{
			return FRoadEdgeId();
		}
		const FCitySimulation& Sim = City.GetSim();
		double Distance = 0.0;
		const FRoadEdgeId Edge = Sim.GetRoads().FindNearestEdge(Cursor.WorldM, Sim.GetData().Roads.MaxWidthM() * 0.5 + PickSlackM, nullptr, &Distance);
		if (!Edge.IsSet())
		{
			return Edge;
		}
		const int32 Type = Sim.GetRoads().GetEdge(Edge).Type;
		const double Half = Sim.GetData().Roads.Types.IsValidIndex(Type) ? Sim.GetData().Roads.Types[Type].WidthM * 0.5 : 0.0;
		return Distance <= Half + PickSlackM ? Edge : FRoadEdgeId();
	}

	FString RoadDescription(const UQuadraCitySubsystem& City, FRoadEdgeId Edge)
	{
		const FCitySimulation& Sim = City.GetSim();
		const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
		const FString Name = Sim.GetData().Roads.Types.IsValidIndex(E.Type) ? Sim.GetData().Roads.Types[E.Type].Name : TEXT("?");
		return FString::Printf(TEXT("%s%s, %.0f m"), *Name, E.bCurved ? TEXT(" em curva") : TEXT(""), E.Length);
	}

	/** Prédio público sob o cursor; INDEX_NONE se não houver. */
	int32 PickPublic(const UQuadraCitySubsystem& City, const FQuadraCursor& Cursor)
	{
		if (!Cursor.bOnGround)
		{
			return INDEX_NONE;
		}
		const FCitySimulation& Sim = City.GetSim();
		const int32 Cell = Sim.GetZones().FindCellContaining(Cursor.WorldM);
		const int32 Building = Cell == INDEX_NONE ? INDEX_NONE : Sim.GetZones().GetCell(Cell).Building;
		return Building != INDEX_NONE && Sim.GetBuildings().Get(Building).IsPublic() ? Building : INDEX_NONE;
	}

	FString PublicDescription(const FCitySimulation& Sim, const FBuilding& Building)
	{
		const FPublicBuildingType& Type = Sim.GetData().Services.Types[Building.PublicType];
		const FString Kind = FString(ServiceKindName(Type.Service)).ToLower();
		return IsUtility(Type.Service)
			? FString::Printf(TEXT("%s (%s), usa %.0f de %.0f"), *Type.Name, *Kind, Building.UsedCapacity, Type.Capacity)
			: FString::Printf(TEXT("%s (%s), atende %.0f de %.0f prédios, raio %.0f m"), *Type.Name, *Kind, Building.UsedCapacity, Type.Capacity, Type.RadiusM);
	}

	/** Situação de energia, água e serviços de um prédio de zona, para a linha de estado. */
	FString ServiceSituation(const FCitySimulation& Sim, const FBuilding& Building)
	{
		if (Building.bAbandoned)
		{
			return FString::Printf(TEXT(", abandonado (some em %d dia(s))"), FMath::Max(0, Sim.GetData().Services.DaysToVanish - Building.DaysAbandoned));
		}
		FString Text;
		if (!Building.bPower || !Building.bWater)
		{
			Text = FString::Printf(TEXT(", %s há %d de %d dia(s)"),
				!Building.bPower && !Building.bWater ? TEXT("sem energia e sem água") : !Building.bPower ? TEXT("sem energia") : TEXT("sem água"),
				Building.DaysUnserved, Sim.GetData().Services.DaysToAbandon);
		}
		TArray<FString> Covered;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			if (Building.HasCoverage(Kind))
			{
				Covered.Add(FString(ServiceKindName(static_cast<EServiceKind>(Kind))).ToLower());
			}
		}
		if (Covered.Num() > 0)
		{
			Text += FString::Printf(TEXT(", com %s"), *FString::Join(Covered, TEXT(", ")));
		}
		return Text;
	}

	/** Os quadrados das células, para destacar onde algo vai ficar. */
	void AddCellSquares(const FZoneGrid& Zones, const TArray<int32>& Cells, const FLinearColor& Color, TArray<FQuadraPreviewShape>& Out)
	{
		const double Size = Zones.GetCellSize();
		for (const int32 Cell : Cells)
		{
			const FZoneCell& C = Zones.GetCell(Cell);
			Out.Add({ { C.Center - C.Forward * Size * 0.45, C.Center + C.Forward * Size * 0.45 }, Size * 0.9, Color });
		}
	}

	class FSelectTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Select; }
		virtual FString GetName() const override { return TEXT("Selecionar"); }
		virtual FString GetStatus(const FQuadraCursor& Cursor) const override
		{
			return Hovered.IsEmpty() ? FString::Printf(TEXT("Selecionar: %s"), *CellText(Cursor)) : FString::Printf(TEXT("Selecionar: %s"), *Hovered);
		}
		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Hovered.Reset();
			if (!City.IsReady() || !Cursor.bOnGround)
			{
				return;
			}
			const FRoadEdgeId Edge = PickRoad(City, Cursor);
			if (Edge.IsSet())
			{
				Hovered = FString::Printf(TEXT("%s (trecho %d)"), *RoadDescription(City, Edge), Edge.Index);
				return;
			}
			// Célula de zona sob o mouse: diz a zona e o prédio, se houver.
			const FCitySimulation& Sim = City.GetSim();
			const int32 Cell = Sim.GetZones().FindCellContaining(Cursor.WorldM);
			if (Cell == INDEX_NONE)
			{
				return;
			}
			const FZoneCell& C = Sim.GetZones().GetCell(Cell);
			const FString Zone = C.Zone == INDEX_NONE ? FString(TEXT("célula sem zona")) : FString::Printf(TEXT("zona %s"), *Sim.GetData().Zones.Types[C.Zone].Name);
			if (C.Building != INDEX_NONE && Sim.GetBuildings().Get(C.Building).IsPublic())
			{
				Hovered = PublicDescription(Sim, Sim.GetBuildings().Get(C.Building));
			}
			else if (C.Building != INDEX_NONE)
			{
				const FBuilding& Building = Sim.GetBuildings().Get(C.Building);
				const FBuildingType& Type = Sim.GetData().Buildings.Types[Building.Type];
				Hovered = FString::Printf(TEXT("%s (nível %d), %s, valor do terreno %.0f, %d domicílio(s), %d vaga(s)%s"), *Type.Name, Type.Level, *Zone,
					Building.LandValue, Type.Households, Type.Jobs, *ServiceSituation(Sim, Building));
			}
			else
			{
				Hovered = Zone;
			}
		}
		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			UE_LOG(LogCity, Log, TEXT("Selecionar: %s"), Hovered.IsEmpty() ? *CellText(Cursor) : *Hovered);
		}

	private:
		FString Hovered;
	};

	class FRoadTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Road; }
		virtual FString GetName() const override { return TEXT("Estrada"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FString GetStatus(const FQuadraCursor& Cursor) const override
		{
			const FString Mode = FString::Printf(TEXT("%s em %s"), *TypeName, bCurve ? TEXT("curva") : TEXT("reta"));
			if (Phase == EPhase::CurveControl)
			{
				return FString::Printf(TEXT("%s: clique onde a curva deve puxar"), *Mode);
			}
			if (bHasPlan)
			{
				return Check.bOk ? FString::Printf(TEXT("%s: %.0f m, %s"), *Mode, Plan.Length, *PlanCost)
					: FString::Printf(TEXT("%s: não dá, %s"), *Mode, *Check.Reason);
			}
			return bCurve
				? FString::Printf(TEXT("%s: clique no começo, no ponto da curva e no fim. R troca o tipo, C volta para reta"), *Mode)
				: FString::Printf(TEXT("%s: clique e arraste (ou clique no começo e no fim). R troca o tipo, C faz curva"), *Mode);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			bHasPlan = false;
			bHasGuide = false;
			bHasHover = false;
			if (!City.IsReady())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FRoadsConfig& Roads = Sim.GetData().Roads;
			TypeIndex = TypeIndex == INDEX_NONE ? Roads.InitialTypeIndex : TypeIndex % Roads.Types.Num();
			// Tipo ainda bloqueado pelos marcos não aparece: pula para o próximo liberado.
			for (int32 i = 0; i < Roads.Types.Num() && !Sim.GetProgression().IsRoadUnlocked(Sim.GetData(), TypeIndex); ++i)
			{
				TypeIndex = (TypeIndex + 1) % Roads.Types.Num();
			}
			TypeName = Roads.Types[TypeIndex].Name;
			TypeWidthM = Roads.Types[TypeIndex].WidthM;
			CellSizeM = Sim.GetData().General.CellSizeM;
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			OkColor = Visual.PreviewOk;
			BadColor = Visual.PreviewBad;
			if (!Cursor.bOnGround)
			{
				return;
			}
			LastCursorM = Cursor.WorldM;

			if (Phase == EPhase::Idle)
			{
				Hover = FRoadPlanner::Snap(Sim.GetRoads(), Sim.GetData(), Cursor.WorldM);
				bHasHover = true;
			}
			else if (Phase == EPhase::CurveControl)
			{
				GuideFrom = FRoadPlanner::Snap(Sim.GetRoads(), Sim.GetData(), StartM).Point;
				bHasGuide = true;
			}
			else
			{
				const FRoadRequest Request = MakeRequest(Cursor.WorldM);
				Plan = FRoadPlanner::Plan(Sim.GetRoads(), Sim.GetData(), Request);
				// A mesma checagem do comando, com o dinheiro junto: o que a prévia diz é o que vale.
				Check = Sim.Preview(FCmdBuildRoad(Request));
				PlanCost = MoneyText(City, Plan.Cost);
				bHasPlan = true;
			}
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			UE_LOG(LogRoads, Verbose, TEXT("Estrada: apertou em (%.1f, %.1f), no chão %d, fase %d"), Cursor.WorldM.X, Cursor.WorldM.Y, Cursor.bOnGround ? 1 : 0, static_cast<int32>(Phase));
			if (!Cursor.bOnGround)
			{
				return;
			}
			switch (Phase)
			{
			case EPhase::Idle:
				StartM = Cursor.WorldM;
				Phase = bCurve ? EPhase::CurveControl : EPhase::Dragging;
				break;
			case EPhase::CurveControl:
				ControlM = Cursor.WorldM;
				Phase = EPhase::CurveEnd;
				break;
			case EPhase::ClickEnd:
			case EPhase::CurveEnd:
				Submit(Cursor, City);
				break;
			default:
				break;
			}
		}

		virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			UE_LOG(LogRoads, Verbose, TEXT("Estrada: soltou em (%.1f, %.1f), fase %d"), Cursor.WorldM.X, Cursor.WorldM.Y, static_cast<int32>(Phase));
			if (Phase != EPhase::Dragging)
			{
				return;
			}
			// Soltou quase no mesmo lugar: vira o modo de clique no começo e clique no fim.
			if (!Cursor.bOnGround || FVector2D::Distance(Cursor.WorldM, StartM) < CellSizeM)
			{
				Phase = EPhase::ClickEnd;
				return;
			}
			Submit(Cursor, City);
		}

		virtual bool OnCancel() override
		{
			if (Phase == EPhase::Idle)
			{
				return false;
			}
			Phase = EPhase::Idle;
			return true;
		}

		virtual void OnToolKey(EQuadraAction Action) override
		{
			if (Action == EQuadraAction::NextType)
			{
				++TypeIndex;
			}
			else if (Action == EQuadraAction::ToggleCurve)
			{
				bCurve = !bCurve;
				Phase = EPhase::Idle;
			}
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override
		{
			if (bHasPlan && Plan.Points.Num() >= 2)
			{
				Out.Shapes.Add({ Plan.Points, TypeWidthM, Check.bOk ? OkColor : BadColor });
			}
			if (bHasGuide)
			{
				Out.Shapes.Add({ { GuideFrom, LastCursorM }, 1.0, OkColor });
			}
			if (bHasHover)
			{
				// Quadrado do tamanho da largura onde a estrada vai começar (mostra o encaixe).
				const FVector2D P = Hover.Point;
				Out.Shapes.Add({ { P - FVector2D(TypeWidthM * 0.5, 0.0), P + FVector2D(TypeWidthM * 0.5, 0.0) }, TypeWidthM, OkColor });
			}
		}

	private:
		enum class EPhase : uint8
		{
			Idle,
			Dragging,
			ClickEnd,
			CurveControl,
			CurveEnd
		};

		FRoadRequest MakeRequest(const FVector2D& EndM) const
		{
			FRoadRequest Request;
			Request.From = StartM;
			Request.To = EndM;
			Request.Type = TypeIndex;
			Request.bCurved = bCurve;
			Request.Control = ControlM;
			return Request;
		}

		void Submit(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City)
		{
			if (!bHasPlan || !Check.bOk)
			{
				UE_LOG(LogRoads, Log, TEXT("Estrada recusada: %s"), bHasPlan ? *Check.Reason : TEXT("sem prévia"));
				if (bHasPlan)
				{
					City.PlaySound(EQuadraSound::Refused);
				}
				if (Phase == EPhase::Dragging)
				{
					Phase = EPhase::Idle;
				}
				return;
			}
			City.Enqueue(MakeUnique<FCmdBuildRoad>(MakeRequest(Cursor.WorldM)));
			// No modo de cliques a próxima estrada começa onde esta terminou.
			if (Phase == EPhase::ClickEnd)
			{
				StartM = Plan.End.Point;
			}
			else
			{
				Phase = EPhase::Idle;
			}
		}

		EPhase Phase = EPhase::Idle;
		FVector2D StartM = FVector2D::ZeroVector;
		FVector2D ControlM = FVector2D::ZeroVector;
		FVector2D LastCursorM = FVector2D::ZeroVector;
		FVector2D GuideFrom = FVector2D::ZeroVector;
		int32 TypeIndex = INDEX_NONE;
		bool bCurve = false;

		bool bHasPlan = false;
		bool bHasGuide = false;
		bool bHasHover = false;
		FRoadPlan Plan;
		FCommandResult Check;
		FRoadAnchor Hover;
		FString PlanCost;
		FString TypeName;
		double TypeWidthM = 8.0;
		double CellSizeM = 8.0;
		FLinearColor OkColor = FLinearColor::Blue;
		FLinearColor BadColor = FLinearColor::Red;
	};

	class FDemolishTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Demolish; }
		virtual FString GetName() const override { return TEXT("Demolir"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FString GetStatus(const FQuadraCursor& Cursor) const override
		{
			return Hovered.IsSet() || HoveredBuilding != INDEX_NONE ? FString::Printf(TEXT("Demolir: %s, volta %s"), *HoveredText, *RefundText)
				: FString(TEXT("Demolir: aponte para uma estrada ou um prédio público (segure e arraste para demolir várias)"));
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Hovered = FRoadEdgeId();
			HoveredBuilding = INDEX_NONE;
			HoveredCells.Reset();
			if (!City.IsReady())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			Highlight = City.GetPresentation().Visual.DemolishHighlight;
			Hovered = PickRoad(City, Cursor);
			if (!Hovered.IsSet())
			{
				HoveredBuilding = PickPublic(City, Cursor);
				if (HoveredBuilding == INDEX_NONE)
				{
					return;
				}
				const FBuilding& Building = Sim.GetBuildings().Get(HoveredBuilding);
				HoveredText = Sim.GetData().Services.Types[Building.PublicType].Name;
				RefundText = MoneyText(City, FCmdDemolishPublicBuilding::RefundOf(Sim, HoveredBuilding));
				AddCellSquares(Sim.GetZones(), Building.Cells, Highlight, HoveredCells);
				if (bPressed && HoveredBuilding != LastDemolishedBuilding)
				{
					Demolish(City);
				}
				return;
			}
			const FRoadEdge& Edge = Sim.GetRoads().GetEdge(Hovered);
			HoveredText = RoadDescription(City, Hovered);
			RefundText = MoneyText(City, FCmdDemolishRoad::RefundOf(Sim, Hovered));
			HoveredPoints = Edge.Points;
			HoveredWidth = (Sim.GetData().Roads.Types.IsValidIndex(Edge.Type) ? Sim.GetData().Roads.Types[Edge.Type].WidthM : 8.0) + 1.0;
			if (bPressed && Hovered != LastDemolished)
			{
				Demolish(City);
			}
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			bPressed = true;
			if (Hovered.IsSet() || HoveredBuilding != INDEX_NONE)
			{
				Demolish(City);
			}
		}

		virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			bPressed = false;
			LastDemolished = FRoadEdgeId();
			LastDemolishedBuilding = INDEX_NONE;
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override
		{
			if (Hovered.IsSet())
			{
				Out.Shapes.Add({ HoveredPoints, HoveredWidth, Highlight });
			}
			Out.Shapes.Append(HoveredCells);
		}

	private:
		void Demolish(UQuadraCitySubsystem& City)
		{
			if (Hovered.IsSet())
			{
				City.Enqueue(MakeUnique<FCmdDemolishRoad>(Hovered));
				LastDemolished = Hovered;
			}
			else
			{
				City.Enqueue(MakeUnique<FCmdDemolishPublicBuilding>(HoveredBuilding));
				LastDemolishedBuilding = HoveredBuilding;
			}
		}

		FRoadEdgeId Hovered;
		FRoadEdgeId LastDemolished;
		int32 HoveredBuilding = INDEX_NONE;
		int32 LastDemolishedBuilding = INDEX_NONE;
		TArray<FQuadraPreviewShape> HoveredCells;
		bool bPressed = false;
		FString HoveredText;
		FString RefundText;
		TArray<FVector2D> HoveredPoints;
		double HoveredWidth = 9.0;
		FLinearColor Highlight = FLinearColor::Red;
	};

	class FZoneTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Zone; }
		virtual FString GetName() const override { return TEXT("Zona"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FString GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (bDragging)
			{
				return Changes > 0 ? FString::Printf(TEXT("%s: %d célula(s)"), *ZoneName, Changes)
					: FString::Printf(TEXT("%s: %s"), *ZoneName, ZoneIndex == INDEX_NONE ? TEXT("nada para apagar aqui") : TEXT("nenhuma célula para zonear aqui"));
			}
			return FString::Printf(TEXT("%s: clique e arraste sobre as células ao lado das estradas. R troca (%s)"), *ZoneName, *Cycle);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Highlight.Reset();
			if (!City.IsReady())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FZonesConfig& ZoneTypes = Sim.GetData().Zones;
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			// O ciclo é zona 0, 1, ..., e por último "apagar" (INDEX_NONE).
			if (ZoneIndex >= ZoneTypes.Types.Num())
			{
				ZoneIndex = INDEX_NONE;
			}
			ZoneName = ZoneIndex == INDEX_NONE ? FString(TEXT("Apagar zona")) : ZoneTypes.Types[ZoneIndex].Name;
			const FLinearColor* Color = ZoneIndex == INDEX_NONE ? nullptr : Visual.ZoneCellColors.Find(ZoneTypes.Types[ZoneIndex].Id);
			PaintColor = Color ? *Color : Visual.DemolishHighlight;
			TArray<FString> Names;
			for (const FZoneType& Type : ZoneTypes.Types)
			{
				Names.Add(Type.Name.ToLower());
			}
			Names.Add(TEXT("apagar"));
			Cycle = FString::Join(Names, TEXT(", "));
			CellSizeM = Sim.GetZones().GetCellSize();
			if (!Cursor.bOnGround)
			{
				return;
			}
			LastCursorM = Cursor.WorldM;

			TArray<int32> Cells;
			if (bDragging)
			{
				Sim.GetZones().QueryCells(Area(Cursor.WorldM, Sim), Cells);
			}
			else
			{
				const int32 Under = Sim.GetZones().FindCellContaining(Cursor.WorldM);
				if (Under != INDEX_NONE)
				{
					Cells.Add(Under);
				}
			}
			Changes = 0;
			for (const int32 Cell : Cells)
			{
				const FZoneCell& C = Sim.GetZones().GetCell(Cell);
				const bool bPublic = C.Building != INDEX_NONE && Sim.GetBuildings().Get(C.Building).IsPublic();
				if (C.Zone != ZoneIndex && !bPublic)
				{
					++Changes;
					Highlight.Add({ { C.Center - C.Forward * CellSizeM * 0.45, C.Center + C.Forward * CellSizeM * 0.45 }, CellSizeM * 0.9, PaintColor });
				}
			}
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (Cursor.bOnGround)
			{
				StartM = Cursor.WorldM;
				bDragging = true;
			}
		}

		virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!bDragging)
			{
				return;
			}
			bDragging = false;
			if (!City.IsReady())
			{
				return;
			}
			const FBox2D Box = Area(Cursor.bOnGround ? Cursor.WorldM : LastCursorM, City.GetSim());
			if (FCmdPaintZone::CountChanges(City.GetSim(), Box, ZoneIndex) > 0)
			{
				City.Enqueue(MakeUnique<FCmdPaintZone>(Box, ZoneIndex));
			}
		}

		virtual bool OnCancel() override
		{
			const bool bWasDragging = bDragging;
			bDragging = false;
			return bWasDragging;
		}

		virtual void OnToolKey(EQuadraAction Action) override
		{
			if (Action == EQuadraAction::NextType)
			{
				ZoneIndex = ZoneIndex == INDEX_NONE ? 0 : ZoneIndex + 1;
			}
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override
		{
			Out.Shapes.Append(Highlight);
			if (bDragging)
			{
				// Contorno do retângulo arrastado.
				const FVector2D A = StartM;
				const FVector2D B = LastCursorM;
				const FVector2D Corners[4] = { A, FVector2D(B.X, A.Y), B, FVector2D(A.X, B.Y) };
				for (int32 i = 0; i < 4; ++i)
				{
					Out.Shapes.Add({ { Corners[i], Corners[(i + 1) % 4] }, 0.6, PaintColor });
				}
			}
		}

	private:
		/** Retângulo arrastado; um clique sem arrastar vira a célula sob o mouse. */
		FBox2D Area(const FVector2D& EndM, const FCitySimulation& Sim) const
		{
			if (FVector2D::Distance(StartM, EndM) < CellSizeM * 0.5)
			{
				const int32 Cell = Sim.GetZones().FindCellContaining(EndM);
				const FVector2D Center = Cell == INDEX_NONE ? EndM : Sim.GetZones().GetCell(Cell).Center;
				return FBox2D(Center, Center).ExpandBy(0.1);
			}
			return FBox2D(FVector2D(FMath::Min(StartM.X, EndM.X), FMath::Min(StartM.Y, EndM.Y)), FVector2D(FMath::Max(StartM.X, EndM.X), FMath::Max(StartM.Y, EndM.Y)));
		}

		int32 ZoneIndex = 0;
		bool bDragging = false;
		FVector2D StartM = FVector2D::ZeroVector;
		FVector2D LastCursorM = FVector2D::ZeroVector;
		int32 Changes = 0;
		double CellSizeM = 8.0;
		FString ZoneName;
		FString Cycle;
		FLinearColor PaintColor = FLinearColor::Green;
		TArray<FQuadraPreviewShape> Highlight;
	};
}

namespace
{
	class FServiceTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Service; }
		virtual FString GetName() const override { return TEXT("Serviços"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FString GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (TypeText.IsEmpty())
			{
				return FString();
			}
			if (bHasCell)
			{
				return Check.bOk ? FString::Printf(TEXT("%s: clique para construir"), *TypeText) : FString::Printf(TEXT("%s: não dá, %s"), *TypeText, *Check.Reason);
			}
			return FString::Printf(TEXT("%s: aponte para as células ao lado de uma estrada. R troca (%s)"), *TypeText, *Cycle);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			bHasCell = false;
			TypeText.Reset();
			if (!City.IsReady())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FServicesConfig& Config = Sim.GetData().Services;
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			TypeIndex = TypeIndex % Config.Types.Num();
			for (int32 i = 0; i < Config.Types.Num() && !Sim.GetProgression().IsPublicUnlocked(Sim.GetData(), TypeIndex); ++i)
			{
				TypeIndex = (TypeIndex + 1) % Config.Types.Num();
			}
			const FPublicBuildingType& Type = Config.Types[TypeIndex];
			const FString Money = MoneyText(City, Type.Cost);
			const FString Upkeep = MoneyText(City, FMath::RoundToInt64(Type.UpkeepPerMonth));
			TypeText = IsUtility(Type.Service)
				? FString::Printf(TEXT("%s, %s, manutenção %s/mês, capacidade %.0f"), *Type.Name, *Money, *Upkeep, Type.Capacity)
				: FString::Printf(TEXT("%s, %s, manutenção %s/mês, atende %.0f prédios num raio de %.0f m"), *Type.Name, *Money, *Upkeep, Type.Capacity, Type.RadiusM);
			TArray<FString> Names;
			for (int32 One = 0; One < Config.Types.Num(); ++One)
			{
				if (Sim.GetProgression().IsPublicUnlocked(Sim.GetData(), One))
				{
					Names.Add(Config.Types[One].Name.ToLower());
				}
			}
			Cycle = FString::Join(Names, TEXT(", "));
			if (!Cursor.bOnGround)
			{
				return;
			}
			const int32 Under = Sim.GetZones().FindCellContaining(Cursor.WorldM);
			if (Under == INDEX_NONE)
			{
				return;
			}
			bHasCell = true;
			FString Reason;
			const TArray<int32> Footprint = FCmdPlacePublicBuilding::FootprintAt(Sim, Cursor.WorldM, TypeIndex, Reason);
			Check = Sim.Preview(FCmdPlacePublicBuilding(Cursor.WorldM, TypeIndex));
			const FLinearColor Color = Check.bOk ? Visual.PreviewOk : Visual.PreviewBad;
			AddCellSquares(Sim.GetZones(), Footprint.Num() > 0 ? Footprint : TArray<int32>{ Under }, Color, Shapes);
			if (Type.RadiusM > 0.0 && Footprint.Num() > 0)
			{
				// O alcance em linha reta, em volta do centro de onde o prédio vai ficar.
				FVector2D Center = FVector2D::ZeroVector;
				for (const int32 Cell : Footprint)
				{
					Center += Sim.GetZones().GetCell(Cell).Center;
				}
				Center /= Footprint.Num();
				constexpr int32 Segments = 96;
				FQuadraPreviewShape Ring;
				Ring.WidthM = 1.5;
				Ring.Color = Visual.ServiceRadius;
				for (int32 i = 0; i <= Segments; ++i)
				{
					const double Angle = 2.0 * UE_DOUBLE_PI * i / Segments;
					Ring.Points.Add(Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Type.RadiusM);
				}
				Shapes.Add(MoveTemp(Ring));
			}
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!bHasCell || !Check.bOk)
			{
				UE_LOG(LogServices, Log, TEXT("Prédio público recusado: %s"), bHasCell ? *Check.Reason : TEXT("fora das células"));
				if (bHasCell)
				{
					City.PlaySound(EQuadraSound::Refused);
				}
				return;
			}
			City.Enqueue(MakeUnique<FCmdPlacePublicBuilding>(Cursor.WorldM, TypeIndex));
		}

		virtual void OnToolKey(EQuadraAction Action) override
		{
			if (Action == EQuadraAction::NextType)
			{
				++TypeIndex;
			}
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override
		{
			Out.Shapes.Append(Shapes);
		}

	private:
		int32 TypeIndex = 0;
		bool bHasCell = false;
		FCommandResult Check;
		FString TypeText;
		FString Cycle;
		TArray<FQuadraPreviewShape> Shapes;
	};
}

TUniquePtr<FQuadraTool> MakeQuadraTool(EQuadraTool Kind)
{
	switch (Kind)
	{
	case EQuadraTool::Road:
		return MakeUnique<FRoadTool>();
	case EQuadraTool::Zone:
		return MakeUnique<FZoneTool>();
	case EQuadraTool::Demolish:
		return MakeUnique<FDemolishTool>();
	case EQuadraTool::Service:
		return MakeUnique<FServiceTool>();
	default:
		return MakeUnique<FSelectTool>();
	}
}
