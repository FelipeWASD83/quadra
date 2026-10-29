#include "QuadraTools.h"
#include "QuadraCitySubsystem.h"
#include "QuadraFormat.h"
#include "QuadraSimLog.h"
#include "RoadCommands.h"
#include "RoadPlanner.h"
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
			if (C.Building != INDEX_NONE)
			{
				const FBuildingType& Type = Sim.GetData().Buildings.Types[Sim.GetBuildings().Get(C.Building).Type];
				Hovered = FString::Printf(TEXT("%s, %s, %d domicílio(s), %d vaga(s)"), *Type.Name, *Zone, Type.Households, Type.Jobs);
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
			return Hovered.IsSet() ? FString::Printf(TEXT("Demolir: %s, volta %s"), *HoveredText, *RefundText)
				: FString(TEXT("Demolir: aponte para uma estrada (segure e arraste para demolir várias)"));
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Hovered = FRoadEdgeId();
			if (!City.IsReady())
			{
				return;
			}
			Hovered = PickRoad(City, Cursor);
			if (!Hovered.IsSet())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FRoadEdge& Edge = Sim.GetRoads().GetEdge(Hovered);
			HoveredText = RoadDescription(City, Hovered);
			RefundText = MoneyText(City, FCmdDemolishRoad::RefundOf(Sim, Hovered));
			HoveredPoints = Edge.Points;
			HoveredWidth = (Sim.GetData().Roads.Types.IsValidIndex(Edge.Type) ? Sim.GetData().Roads.Types[Edge.Type].WidthM : 8.0) + 1.0;
			Highlight = City.GetPresentation().Visual.DemolishHighlight;
			if (bPressed && Hovered != LastDemolished)
			{
				Demolish(City);
			}
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			bPressed = true;
			if (Hovered.IsSet())
			{
				Demolish(City);
			}
		}

		virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			bPressed = false;
			LastDemolished = FRoadEdgeId();
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override
		{
			if (Hovered.IsSet())
			{
				Out.Shapes.Add({ HoveredPoints, HoveredWidth, Highlight });
			}
		}

	private:
		void Demolish(UQuadraCitySubsystem& City)
		{
			City.Enqueue(MakeUnique<FCmdDemolishRoad>(Hovered));
			LastDemolished = Hovered;
		}

		FRoadEdgeId Hovered;
		FRoadEdgeId LastDemolished;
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
				if (C.Zone != ZoneIndex)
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
	default:
		return MakeUnique<FSelectTool>();
	}
}
