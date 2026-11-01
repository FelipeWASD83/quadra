#include "QuadraTools.h"
#include "LandCommands.h"
#include "QuadraCitySubsystem.h"
#include "QuadraFormat.h"
#include "QuadraSimLog.h"
#include "RoadCommands.h"
#include "WardCommands.h"
#include "RoadPlanner.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "District.h"
#include "Traffic.h"
#include "RoadGeometry.h"
#include "QuadraText.h"
#include "TransitCommands.h"
#include "CivicCommands.h"

#define LOCTEXT_NAMESPACE "Quadra.Ferramentas"

namespace
{
	/** Folga além da meia largura para o mouse "pegar" uma estrada (metros). */
	constexpr double PickSlackM = 2.0;

	FText CellText(const FQuadraCursor& Cursor)
	{
		if (!Cursor.bOnGround || !Cursor.bInsideMap)
		{
			return LOCTEXT("ForaDoMapa", "fora do mapa");
		}
		return FText::Format(LOCTEXT("Celula", "célula {0}, {1}"), FText::AsCultureInvariant(FString::FromInt(Cursor.Cell.X)), FText::AsCultureInvariant(FString::FromInt(Cursor.Cell.Y)));
	}

	FText Meters(double Value)
	{
		return FText::Format(LOCTEXT("Metros", "{0} m"), FText::AsNumber(FMath::RoundToInt64(Value)));
	}

	FText RoadTypeName(const FCityData& Data, int32 Type)
	{
		return Data.Roads.Types.IsValidIndex(Type) ? QuadraText::Name(TEXT("estradas"), Data.Roads.Types[Type].Id, Data.Roads.Types[Type].Name) : FText::AsCultureInvariant(TEXT("?"));
	}

	FText PublicTypeName(const FCityData& Data, int32 Type)
	{
		return QuadraText::Name(TEXT("servicos"), Data.Services.Types[Type].Id, Data.Services.Types[Type].Name);
	}

	FText ZoneTypeName(const FCityData& Data, int32 Zone)
	{
		return QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Zone].Id, Data.Zones.Types[Zone].Name);
	}

	FText MoneyText(const UQuadraCitySubsystem& City, int64 Amount)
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

	FText RoadDescription(const UQuadraCitySubsystem& City, FRoadEdgeId Edge)
	{
		const FCitySimulation& Sim = City.GetSim();
		const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
		const FText Name = RoadTypeName(Sim.GetData(), E.Type);
		return E.bCurved
			? FText::Format(LOCTEXT("EstradaCurva", "{0} em curva, {1}"), Name, Meters(E.Length))
			: FText::Format(LOCTEXT("EstradaReta", "{0}, {1}"), Name, Meters(E.Length));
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

	FText PublicDescription(const FCitySimulation& Sim, const FBuilding& Building)
	{
		const FPublicBuildingType& Type = Sim.GetData().Services.Types[Building.PublicType];
		const FText Name = PublicTypeName(Sim.GetData(), Building.PublicType);
		const FText Used = FText::AsNumber(FMath::RoundToInt64(Building.UsedCapacity));
		const FText Capacity = FText::AsNumber(FMath::RoundToInt64(Type.Capacity));
		if (Type.Service == EServiceKind::Cemetery)
		{
			return FText::Format(LOCTEXT("CemiterioUso", "{0}: {1} de {2} lugares ocupados"), Name, FText::AsNumber(FMath::RoundToInt64(Building.Stored)), Capacity);
		}
		if (Type.Service == EServiceKind::Education)
		{
			return FText::Format(LOCTEXT("EscolaUso", "{0}: {1} vagas de aluno, até {2} pelo caminho das ruas{3}"), Name, Capacity, Meters(Type.RadiusM),
				Type.bPrivateSchool ? LOCTEXT("EscolaPrivadaUso", " (particular: cobra mensalidade; dá para desapropriar no menu Educação)") : FText::GetEmpty());
		}
		return IsUtility(Type.Service)
			? FText::Format(LOCTEXT("UtilidadeUso", "{0} ({1}), usa {2} de {3}"), Name, ServiceKindName(Type.Service), Used, Capacity)
			: FText::Format(LOCTEXT("ServicoUso", "{0} ({1}), atende {2} de {3} prédios, raio {4}"), Name, ServiceKindName(Type.Service), Used, Capacity, Meters(Type.RadiusM));
	}

	/** Situação de energia, água e serviços de um prédio de zona, para a linha de estado. */
	FText ServiceSituation(const FCitySimulation& Sim, const FBuilding& Building)
	{
		if (Building.bAbandoned)
		{
			return FText::Format(LOCTEXT("Abandonado", ", abandonado (some em {0} dia(s))"), FMath::Max(0, Sim.GetData().Services.DaysToVanish - Building.DaysAbandoned));
		}
		FText Text = FText::GetEmpty();
		if (!Building.bPower || !Building.bWater)
		{
			const FText Missing = !Building.bPower && !Building.bWater ? LOCTEXT("SemAmbos", "sem energia e sem água")
				: !Building.bPower ? LOCTEXT("SemEnergia", "sem energia") : LOCTEXT("SemAgua", "sem água");
			Text = FText::Format(LOCTEXT("SemHaDias", ", {0} há {1} de {2} dia(s)"), Missing, Building.DaysUnserved, Sim.GetData().Services.DaysToAbandon);
		}
		TArray<FText> Covered;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			if (Building.HasCoverage(Kind))
			{
				Covered.Add(ServiceKindName(static_cast<EServiceKind>(Kind)));
			}
		}
		if (Covered.Num() > 0)
		{
			Text = FText::Format(LOCTEXT("ComServicos", "{0}, com {1}"), Text, QuadraText::JoinAnd(Covered));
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
		virtual FText GetName() const override { return LOCTEXT("Selecionar", "Selecionar"); }
		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			return FText::Format(LOCTEXT("SelecionarStatus", "Selecionar: {0}"), Hovered.IsEmpty() ? CellText(Cursor) : Hovered);
		}
		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Hovered = FText::GetEmpty();
			if (!City.IsReady() || !Cursor.bOnGround)
			{
				return;
			}
			const FRoadEdgeId Edge = PickRoad(City, Cursor);
			if (Edge.IsSet())
			{
				Hovered = FText::Format(LOCTEXT("Trecho", "{0} (trecho {1})"), RoadDescription(City, Edge), FText::AsCultureInvariant(FString::FromInt(Edge.Index)));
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
			const FText Zone = C.Zone == INDEX_NONE ? LOCTEXT("SemZona", "célula sem zona") : FText::Format(LOCTEXT("ZonaX", "zona {0}"), ZoneTypeName(Sim.GetData(), C.Zone));
			if (C.Building != INDEX_NONE && Sim.GetBuildings().Get(C.Building).IsPublic())
			{
				Hovered = PublicDescription(Sim, Sim.GetBuildings().Get(C.Building));
			}
			else if (C.Building != INDEX_NONE)
			{
				const FBuilding& Building = Sim.GetBuildings().Get(C.Building);
				const FBuildingType& Type = Sim.GetData().Buildings.Types[Building.Type];
				FFormatNamedArguments Args;
				Args.Add(TEXT("Nome"), QuadraText::Name(TEXT("predios"), Type.Id, Type.Name));
				Args.Add(TEXT("Nivel"), Type.Level);
				Args.Add(TEXT("Zona"), Zone);
				Args.Add(TEXT("Valor"), FText::AsNumber(FMath::RoundToInt64(Building.LandValue)));
				Args.Add(TEXT("Domicilios"), Type.Households);
				Args.Add(TEXT("Vagas"), Type.Jobs);
				Args.Add(TEXT("Situacao"), ServiceSituation(Sim, Building));
				Hovered = FText::Format(LOCTEXT("PredioInfo", "{Nome} (nível {Nivel}), {Zona}, valor do terreno {Valor}, {Domicilios} domicílio(s), {Vagas} vaga(s){Situacao}"), Args);
			}
			else
			{
				Hovered = Zone;
			}
		}
		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			UE_LOG(LogCity, Log, TEXT("Selecionar: %s"), *(Hovered.IsEmpty() ? CellText(Cursor) : Hovered).ToString());
			// Ciclo 14: o prédio de zona clicado abre o painel dele; ciclo 17: o trecho também. Clicar fora fecha.
			Selected = INDEX_NONE;
			SelectedRoad = FRoadEdgeId();
			if (City.IsReady() && Cursor.bOnGround)
			{
				const FCitySimulation& Sim = City.GetSim();
				SelectedRoad = PickRoad(City, Cursor);
				if (SelectedRoad.IsSet())
				{
					return;
				}
				const int32 Cell = Sim.GetZones().FindCellContaining(Cursor.WorldM);
				const int32 Building = Cell == INDEX_NONE ? INDEX_NONE : Sim.GetZones().GetCell(Cell).Building;
				Selected = Building != INDEX_NONE && !Sim.GetBuildings().Get(Building).IsPublic() ? Building : INDEX_NONE;
			}
		}
		virtual bool OnCancel() override
		{
			const bool bHad = Selected != INDEX_NONE || SelectedRoad.IsSet();
			Selected = INDEX_NONE;
			SelectedRoad = FRoadEdgeId();
			return bHad;
		}
		virtual int32 GetSelectedBuilding() const override { return Selected; }
		virtual FRoadEdgeId GetSelectedRoad() const override { return SelectedRoad; }
		virtual void ClearSelection() override { Selected = INDEX_NONE; SelectedRoad = FRoadEdgeId(); }

	private:
		FText Hovered;
		int32 Selected = INDEX_NONE;
		FRoadEdgeId SelectedRoad;
	};

	class FRoadTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Road; }
		virtual FText GetName() const override { return LOCTEXT("Estrada", "Estrada"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (bConvert)
			{
				// Ciclo 12: converter o trecho embaixo do cursor para o tipo escolhido.
				if (!ConvertEdge.IsSet())
				{
					return FText::Format(LOCTEXT("ComoConverter", "Converter para {0}: clique numa via"), TypeName);
				}
				return ConvertCheck.bOk ? FText::Format(LOCTEXT("ConverterOk", "Converter para {0}: {1}, {2}"), TypeName, Meters(ConvertLengthM), ConvertCost)
					: FText::Format(LOCTEXT("ConverterNaoDa", "Converter para {0}: não dá, {1}"), TypeName, ConvertCheck.Reason);
			}
			const FText Mode = FText::Format(bCurve ? LOCTEXT("ModoCurva", "{0} em curva") : LOCTEXT("ModoReta", "{0} em reta"), TypeName);
			if (Phase == EPhase::CurveControl)
			{
				return FText::Format(LOCTEXT("PuxarCurva", "{0}: clique onde a curva deve puxar"), Mode);
			}
			if (bHasPlan)
			{
				if (Check.bOk && Plan.BridgeLengthM > 0.0)
				{
					return FText::Format(LOCTEXT("PlanoPonte", "{0}: {1} ({2} de ponte), {3}"), Mode, Meters(Plan.Length), Meters(Plan.BridgeLengthM), PlanCost);
				}
				return Check.bOk ? FText::Format(LOCTEXT("PlanoOk", "{0}: {1}, {2}"), Mode, Meters(Plan.Length), PlanCost)
					: FText::Format(LOCTEXT("NaoDa", "{0}: não dá, {1}"), Mode, Check.Reason);
			}
			return bCurve
				? FText::Format(LOCTEXT("ComoCurva", "{0}: clique no começo, no ponto da curva e no fim"), Mode)
				: FText::Format(LOCTEXT("ComoReta", "{0}: clique e arraste (ou clique no começo e no fim)"), Mode);
		}

		virtual bool SelectType(const FString& Id, const FCitySimulation& Sim) override
		{
			const int32 Found = Sim.GetData().Roads.FindType(Id);
			if (Found == INDEX_NONE)
			{
				return false;
			}
			TypeIndex = Found;
			Phase = EPhase::Idle;
			return true;
		}
		virtual FString GetTypeId(const FCitySimulation& Sim) const override
		{
			const int32 Type = TypeIndex == INDEX_NONE ? Sim.GetData().Roads.InitialTypeIndex : TypeIndex % Sim.GetData().Roads.Types.Num();
			return Sim.GetData().Roads.Types[Type].Id;
		}
		virtual bool IsCurve() const override { return bCurve; }
		virtual void SetCurve(bool bInCurve) override
		{
			if (bInCurve != bCurve)
			{
				bCurve = bInCurve;
				bConvert = bConvert && !bCurve;
				Phase = EPhase::Idle;
			}
		}
		virtual bool IsToggleOn(const FString& Toggle) const override
		{
			return Toggle == TEXT("converter") ? bConvert : FQuadraTool::IsToggleOn(Toggle);
		}
		virtual void SetToggle(const FString& Toggle, bool bOn) override
		{
			if (Toggle != TEXT("converter"))
			{
				FQuadraTool::SetToggle(Toggle, bOn);
				return;
			}
			bConvert = bOn;
			bCurve = bCurve && !bConvert;
			Phase = EPhase::Idle;
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			bHasPlan = false;
			bHasGuide = false;
			bHasHover = false;
			ConvertEdge = FRoadEdgeId();
			if (!City.IsReady())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FRoadsConfig& Roads = Sim.GetData().Roads;
			TypeIndex = TypeIndex == INDEX_NONE ? Roads.InitialTypeIndex : TypeIndex % Roads.Types.Num();
			// Tipo ainda bloqueado pelos marcos não aparece: pula para o próximo liberado.
			for (int32 i = 0; i < Roads.Types.Num() && !Sim.IsUnlocked(EUnlockKind::Road, TypeIndex); ++i)
			{
				TypeIndex = (TypeIndex + 1) % Roads.Types.Num();
			}
			TypeName = RoadTypeName(Sim.GetData(), TypeIndex);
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

			if (bConvert)
			{
				ConvertEdge = Sim.GetRoads().FindNearestEdge(Cursor.WorldM, Roads.MaxWidthM() * 0.5 + 2.0);
				if (ConvertEdge.IsSet())
				{
					const FRoadEdge& Edge = Sim.GetRoads().GetEdge(ConvertEdge);
					ConvertPoints = Edge.Points;
					ConvertLengthM = Edge.Length;
					ConvertCheck = Sim.Preview(FCmdConvertRoad(ConvertEdge, TypeIndex));
					ConvertCost = MoneyText(City, FCmdConvertRoad::CostOf(Sim, ConvertEdge, TypeIndex));
				}
				return;
			}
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
				Plan = FRoadPlanner::Plan(Sim.GetRoads(), Sim.GetData(), Request, &Sim.GetTerrain());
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
			if (bConvert)
			{
				if (ConvertEdge.IsSet() && ConvertCheck.bOk)
				{
					City.Enqueue(MakeUnique<FCmdConvertRoad>(ConvertEdge, TypeIndex));
				}
				else if (ConvertEdge.IsSet())
				{
					City.PlaySound(EQuadraSound::Refused);
				}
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
			if (bConvert)
			{
				if (ConvertEdge.IsSet() && ConvertPoints.Num() >= 2)
				{
					Out.Shapes.Add({ ConvertPoints, TypeWidthM, ConvertCheck.bOk ? OkColor : BadColor });
				}
				return;
			}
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
				UE_LOG(LogRoads, Log, TEXT("Estrada recusada: %s"), bHasPlan ? *Check.Reason.ToString() : TEXT("sem prévia"));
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
		bool bConvert = false;
		FRoadEdgeId ConvertEdge;
		TArray<FVector2D> ConvertPoints;
		double ConvertLengthM = 0.0;
		FCommandResult ConvertCheck;
		FText ConvertCost;

		bool bHasPlan = false;
		bool bHasGuide = false;
		bool bHasHover = false;
		FRoadPlan Plan;
		FCommandResult Check;
		FRoadAnchor Hover;
		FText PlanCost;
		FText TypeName;
		double TypeWidthM = 8.0;
		double CellSizeM = 8.0;
		FLinearColor OkColor = FLinearColor::Blue;
		FLinearColor BadColor = FLinearColor::Red;
	};

	class FDemolishTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Demolish; }
		virtual FText GetName() const override { return LOCTEXT("Demolir", "Demolir"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			return Hovered.IsSet() || HoveredBuilding != INDEX_NONE ? FText::Format(LOCTEXT("DemolirVolta", "Demolir: {0}, volta {1}"), HoveredText, RefundText)
				: LOCTEXT("DemolirComo", "Demolir: aponte para uma estrada ou um prédio público (segure e arraste para demolir várias)");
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
				HoveredText = PublicTypeName(Sim.GetData(), Building.PublicType);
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
		FText HoveredText;
		FText RefundText;
		TArray<FVector2D> HoveredPoints;
		double HoveredWidth = 9.0;
		FLinearColor Highlight = FLinearColor::Red;
	};

	class FZoneTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Zone; }
		virtual FText GetName() const override { return LOCTEXT("Zona", "Zona"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (bDragging)
			{
				return Changes > 0 ? FText::Format(LOCTEXT("Celulas", "{0}: {1} célula(s)"), ZoneName, Changes)
					: FText::Format(LOCTEXT("ZonaNada", "{0}: {1}"), ZoneName, ZoneIndex == INDEX_NONE
						? NSLOCTEXT("Quadra.Zonas", "NadaApagar", "nada para apagar aqui") : NSLOCTEXT("Quadra.Zonas", "NadaZonear", "nenhuma célula para zonear aqui"));
			}
			return FText::Format(LOCTEXT("ZonaComo", "{0}: clique e arraste sobre as células ao lado das estradas"), ZoneName);
		}

		virtual bool SelectType(const FString& Id, const FCitySimulation& Sim) override
		{
			if (Id == TEXT("apagar"))
			{
				ZoneIndex = INDEX_NONE;
				return true;
			}
			const int32 Found = Sim.GetData().Zones.FindType(Id);
			if (Found == INDEX_NONE)
			{
				return false;
			}
			ZoneIndex = Found;
			return true;
		}
		virtual FString GetTypeId(const FCitySimulation& Sim) const override
		{
			return Sim.GetData().Zones.Types.IsValidIndex(ZoneIndex) ? Sim.GetData().Zones.Types[ZoneIndex].Id : FString(TEXT("apagar"));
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
			ZoneName = ZoneIndex == INDEX_NONE ? LOCTEXT("ApagarZona", "Apagar zona") : ZoneTypeName(Sim.GetData(), ZoneIndex);
			const FLinearColor* Color = ZoneIndex == INDEX_NONE ? nullptr : Visual.ZoneCellColors.Find(ZoneTypes.Types[ZoneIndex].Id);
			PaintColor = Color ? *Color : Visual.DemolishHighlight;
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
		FText ZoneName;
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
		virtual FText GetName() const override { return LOCTEXT("Servicos", "Serviços"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (TypeText.IsEmpty())
			{
				return FText::GetEmpty();
			}
			if (bHasCell)
			{
				return Check.bOk ? FText::Format(LOCTEXT("CliqueConstruir", "{0}: clique para construir"), TypeText)
					: FText::Format(LOCTEXT("NaoDa", "{0}: não dá, {1}"), TypeText, Check.Reason);
			}
			return FText::Format(LOCTEXT("ApontePublico", "{0}: aponte para as células ao lado de uma estrada"), TypeText);
		}

		virtual bool SelectType(const FString& Id, const FCitySimulation& Sim) override
		{
			const int32 Found = Sim.GetData().Services.FindType(Id);
			if (Found == INDEX_NONE)
			{
				return false;
			}
			TypeIndex = Found;
			return true;
		}
		virtual FString GetTypeId(const FCitySimulation& Sim) const override
		{
			return Sim.GetData().Services.Types[TypeIndex % Sim.GetData().Services.Types.Num()].Id;
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			bHasCell = false;
			TypeText = FText::GetEmpty();
			if (!City.IsReady())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FServicesConfig& Config = Sim.GetData().Services;
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			TypeIndex = TypeIndex % Config.Types.Num();
			for (int32 i = 0; i < Config.Types.Num() && !Sim.IsUnlocked(EUnlockKind::Public, TypeIndex); ++i)
			{
				TypeIndex = (TypeIndex + 1) % Config.Types.Num();
			}
			const FPublicBuildingType& Type = Config.Types[TypeIndex];
			const FText Money = MoneyText(City, Type.Cost);
			const FText Upkeep = MoneyText(City, FMath::RoundToInt64(Type.UpkeepPerMonth));
			const FText Name = PublicTypeName(Sim.GetData(), TypeIndex);
			const FText Capacity = FText::AsNumber(FMath::RoundToInt64(Type.Capacity));
			if (Type.Service == EServiceKind::Transport)
			{
				TypeText = FText::Format(LOCTEXT("TransporteInfo", "{0}, {1}, manutenção {2}/mês, traz até {3} pessoas e {4} de carga por dia{5}"), Name, Money, Upkeep,
					FText::AsNumber(FMath::RoundToInt64(Type.MigrationPerDay)), FText::AsNumber(FMath::RoundToInt64(Type.TradePerDay)),
					Type.bNeedsWater ? LOCTEXT("NaMargem", ", na beira da água") : FText::GetEmpty());
			}
			else
			{
				// M17: escola conta alunos pelo caminho das ruas; cemitério conta lugares.
				TypeText = IsUtility(Type.Service)
					? FText::Format(LOCTEXT("UtilidadeInfo", "{0}, {1}, manutenção {2}/mês, capacidade {3}"), Name, Money, Upkeep, Capacity)
					: Type.Service == EServiceKind::Education
					? FText::Format(LOCTEXT("EscolaInfo", "{0}, {1}, manutenção {2}/mês, {3} alunos até {4} pelo caminho das ruas"), Name, Money, Upkeep, Capacity, Meters(Type.RadiusM))
					: Type.Service == EServiceKind::Cemetery
					? FText::Format(LOCTEXT("CemiterioInfo", "{0}, {1}, manutenção {2}/mês, {3} lugares"), Name, Money, Upkeep, Capacity)
					: FText::Format(LOCTEXT("ServicoInfo", "{0}, {1}, manutenção {2}/mês, atende {3} prédios num raio de {4}"), Name, Money, Upkeep, Capacity, Meters(Type.RadiusM));
			}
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
			FText Reason;
			const TArray<int32> Footprint = FCmdPlacePublicBuilding::FootprintAt(Sim, Cursor.WorldM, TypeIndex, Reason);
			Check = Sim.Preview(FCmdPlacePublicBuilding(Cursor.WorldM, TypeIndex));
			const FLinearColor Color = Check.bOk ? Visual.PreviewOk : Visual.PreviewBad;
			AddCellSquares(Sim.GetZones(), Footprint.Num() > 0 ? Footprint : TArray<int32>{ Under }, Color, Shapes);
			if (Type.RadiusM > 0.0 && Type.Service != EServiceKind::Transport && Footprint.Num() > 0)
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
				UE_LOG(LogServices, Log, TEXT("Prédio público recusado: %s"), bHasCell ? *Check.Reason.ToString() : TEXT("fora das células"));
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
		FText TypeText;
		TArray<FQuadraPreviewShape> Shapes;
	};
}

namespace
{
	class FLandTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Land; }
		virtual FText GetName() const override { return LOCTEXT("Terrenos", "Terrenos"); }
		virtual bool UsesCellCursor() const override { return false; }
		virtual bool SelectType(const FString& Id, const FCitySimulation& Sim) override { return Id == TEXT("comprar"); }
		virtual FString GetTypeId(const FCitySimulation& Sim) const override { return TEXT("comprar"); }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (Plot == INDEX_NONE)
			{
				return LOCTEXT("ApontaTerreno", "Terrenos: aponte para um terreno vizinho dos seus");
			}
			if (bOwned)
			{
				return FText::Format(LOCTEXT("TerrenoSeu", "{0}: já é seu"), Info);
			}
			return Check.bOk ? FText::Format(LOCTEXT("TerrenoComprar", "{0}: {1}, clique para comprar"), Info, Price)
				: FText::Format(LOCTEXT("TerrenoNaoDa", "{0}: não dá, {1}"), Info, Check.Reason);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			Plot = INDEX_NONE;
			if (!City.IsReady() || !Cursor.bOnGround)
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FLandPlots& Plots = Sim.GetPlots();
			Plot = Plots.PlotAt(Cursor.WorldM);
			if (Plot == INDEX_NONE)
			{
				return;
			}
			bOwned = Plots.IsOwned(Plot);
			Check = Sim.Preview(FCmdBuyPlot(Plot));
			Price = MoneyText(City, Plots.NextPrice(Sim.GetData().Plots));
			const FPlotsConfig& Config = Sim.GetData().Plots;
			const int32 Profile = Plots.GetProfile(Plot);
			const FText ProfileName = Config.Profiles.IsValidIndex(Profile)
				? QuadraText::Name(TEXT("terrenos"), Config.Profiles[Profile].Id, Config.Profiles[Profile].Name) : FText::GetEmpty();
			const FIntPoint Where = Plots.CoordOf(Plot);
			Info = FText::Format(LOCTEXT("TerrenoInfo", "Terreno {0}-{1} ({2})"), Where.X + 1, Where.Y + 1, ProfileName);

			// Contorno do terreno apontado, um pouco para dentro da divisa.
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			const FBox2D Box = Plots.Bounds(Plot).ExpandBy(-4.0);
			FQuadraPreviewShape Outline;
			Outline.WidthM = 6.0;
			Outline.Color = bOwned ? Visual.PreviewOk : (Check.bOk ? Visual.CursorColors[static_cast<int32>(EQuadraTool::Land)] : Visual.PreviewBad);
			Outline.Points = { Box.Min, FVector2D(Box.Max.X, Box.Min.Y), Box.Max, FVector2D(Box.Min.X, Box.Max.Y), Box.Min };
			Shapes.Add(MoveTemp(Outline));
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (Plot == INDEX_NONE || bOwned)
			{
				return;
			}
			if (!Check.bOk)
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			City.Enqueue(MakeUnique<FCmdBuyPlot>(Plot));
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override
		{
			Out.Shapes.Append(Shapes);
		}

	private:
		int32 Plot = INDEX_NONE;
		bool bOwned = false;
		FCommandResult Check;
		FText Info;
		FText Price;
		TArray<FQuadraPreviewShape> Shapes;
	};
}

namespace
{
	/** Círculo de prévia em volta de um ponto (cruzamento escolhido). */
	FQuadraPreviewShape Ring(const FVector2D& Center, double Radius, double Width, const FLinearColor& Color)
	{
		FQuadraPreviewShape Shape;
		Shape.WidthM = Width;
		Shape.Color = Color;
		for (int32 i = 0; i <= 24; ++i)
		{
			const double A = 2.0 * PI * i / 24;
			Shape.Points.Add(Center + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Radius);
		}
		return Shape;
	}

	FText ControlName(ENodeControl Control)
	{
		switch (Control)
		{
		case ENodeControl::Auto: return LOCTEXT("ControleAuto", "Automático");
		case ENodeControl::None: return LOCTEXT("ControleNenhum", "Sem controle");
		case ENodeControl::Signal: return LOCTEXT("ControleSinal", "Sinal");
		case ENodeControl::Stop: return LOCTEXT("ControlePare", "Pare");
		case ENodeControl::Yield: return LOCTEXT("ControlePreferencia", "Dê a preferência");
		case ENodeControl::RoundaboutS: return LOCTEXT("ControleRotP", "Rotatória pequena");
		case ENodeControl::RoundaboutM: return LOCTEXT("ControleRotM", "Rotatória média");
		case ENodeControl::RoundaboutL: return LOCTEXT("ControleRotG", "Rotatória grande");
		default: return FText::GetEmpty();
		}
	}

	FText LayoutName(EDistrictLayout Layout)
	{
		switch (Layout)
		{
		case EDistrictLayout::Grid: return LOCTEXT("MoldeGrade", "grade");
		case EDistrictLayout::LongBlocks: return LOCTEXT("MoldeLongos", "quarteirões longos");
		case EDistrictLayout::Radial: return LOCTEXT("MoldeRadial", "radial");
		case EDistrictLayout::Organic: return LOCTEXT("MoldeOrganico", "orgânico");
		case EDistrictLayout::CulDeSac: return LOCTEXT("MoldeSemSaida", "ruas sem saída");
		default: return FText::GetEmpty();
		}
	}

	/** Inverter o sentido de uma via de mão única: aponta e clica. */
	class FOnewayTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Oneway; }
		virtual FText GetName() const override { return LOCTEXT("Sentido", "Inverter sentido"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (!Hovered.IsSet())
			{
				return LOCTEXT("SentidoComo", "Inverter sentido: aponte para uma via de mão única e clique");
			}
			return bOneway ? LOCTEXT("SentidoClique", "Inverter sentido: clique para a mão única ir para o outro lado")
				: LOCTEXT("SentidoDupla", "Inverter sentido: esta via é de mão dupla");
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			Hovered = City.IsReady() ? PickRoad(City, Cursor) : FRoadEdgeId();
			if (!Hovered.IsSet())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FRoadEdge& Edge = Sim.GetRoads().GetEdge(Hovered);
			bOneway = Edge.Oneway != ERoadOneway::Both;
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			const FLinearColor Color = bOneway ? Visual.CursorColors[static_cast<int32>(EQuadraTool::Oneway)] : Visual.PreviewBad;
			const double Width = Sim.GetData().Roads.Types.IsValidIndex(Edge.Type) ? Sim.GetData().Roads.Types[Edge.Type].WidthM : 8.0;
			Shapes.Add({ Edge.Points, Width + 1.0, Color.CopyWithNewOpacity(0.5f) });
			// Setas do sentido que vai ficar depois do clique.
			const bool bForwardAfter = Edge.Oneway == ERoadOneway::BtoA;
			for (double S = 10.0; bOneway && S < Edge.Length - 6.0; S += 25.0)
			{
				const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, S);
				const FVector2D Dir = bForwardAfter ? P.Tangent : -P.Tangent;
				const FVector2D Side(-Dir.Y, Dir.X);
				Shapes.Add({ { P.Point - Dir * 3.0 + Side * 2.0, P.Point + Dir * 1.5, P.Point - Dir * 3.0 - Side * 2.0 }, 0.8, Color });
			}
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!Hovered.IsSet())
			{
				return;
			}
			if (!bOneway)
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			City.Enqueue(MakeUnique<FCmdFlipOneway>(Hovered));
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		FRoadEdgeId Hovered;
		bool bOneway = false;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Controle de cruzamento: escolhe o tipo no submenu, aponta para o cruzamento e clica. */
	class FControlTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Control; }
		virtual FText GetName() const override { return LOCTEXT("Controle", "Controle de cruzamento"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual bool SelectType(const FString& Id, const FCitySimulation& Sim) override
		{
			const int32 Found = FindNodeControl(Id);
			if (Found == INDEX_NONE)
			{
				return false;
			}
			Control = static_cast<ENodeControl>(Found);
			return true;
		}
		virtual FString GetTypeId(const FCitySimulation& Sim) const override { return NodeControlId(Control); }

		virtual void OnToolKey(EQuadraAction Action) override
		{
			if (Action == EQuadraAction::NextType)
			{
				Control = static_cast<ENodeControl>((static_cast<int32>(Control) + 1) % NodeControlCount);
			}
		}

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (!Node.IsSet())
			{
				// Longe de cruzamento não há "agora" para mostrar.
				return FText::Format(LOCTEXT("ControleApontar", "{0}: aponte para um cruzamento e clique"), ControlName(Control));
			}
			return Check.bOk ? FText::Format(LOCTEXT("ControleCusto", "{0} aqui (agora: {1}), {2}"), ControlName(Control), NowText, CostText)
				: FText::Format(LOCTEXT("ControleNao", "{0}: {1}"), ControlName(Control), Check.Reason);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			Node = FRoadNodeId();
			NowText = FText::GetEmpty();
			if (!City.IsReady() || !Cursor.bOnGround)
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			if (Selected.IsSet() && Sim.GetRoads().IsAlive(Selected))
			{
				Shapes.Add(Ring(Sim.GetRoads().GetNode(Selected).Position, 13.0, 0.8, City.GetPresentation().Visual.CursorColors[static_cast<int32>(EQuadraTool::Select)]));
			}
			Node = Sim.GetRoads().FindNearestNode(Cursor.WorldM, 14.0);
			if (!Node.IsSet())
			{
				return;
			}
			NowText = ControlName(FTrafficSystem::EffectiveControl(Sim.GetRoads(), Sim.GetData(), Node));
			Check = Sim.Preview(FCmdSetNodeControl(Node, Control));
			CostText = MoneyText(City, Check.Cost);
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			Shapes.Add(Ring(Sim.GetRoads().GetNode(Node).Position, 10.0, 1.2, Check.bOk ? Visual.CursorColors[static_cast<int32>(EQuadraTool::Control)] : Visual.PreviewBad));
		}

		virtual FRoadNodeId* SelectedNode() override { return &Selected; }

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!Node.IsSet())
			{
				return;
			}
			// O cruzamento clicado vira o do painel do sinal, mesmo que o controle já seja este.
			Selected = Node;
			if (!Check.bOk)
			{
				if (FTrafficSystem::EffectiveControl(City.GetSim().GetRoads(), City.GetSim().GetData(), Node) != Control)
				{
					City.PlaySound(EQuadraSound::Refused);
				}
				return;
			}
			City.Enqueue(MakeUnique<FCmdSetNodeControl>(Node, Control));
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		ENodeControl Control = ENodeControl::Signal;
		FRoadNodeId Node;
		FRoadNodeId Selected;
		FCommandResult Check;
		FText NowText;
		FText CostText;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Faixa de pedestres: perto do cruzamento vai no braço dele, no meio do trecho vai ali; clicar de novo tira. */
	class FCrossingTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Crossing; }
		virtual FText GetName() const override { return LOCTEXT("Faixa", "Faixa de pedestres"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (!Edge.IsSet())
			{
				return LOCTEXT("FaixaComo", "Faixa de pedestres: aponte para a rua (perto do cruzamento ou no meio) e clique; clicar onde já tem tira");
			}
			return Check.bOk ? FText::Format(bAtNode ? LOCTEXT("FaixaCruzamento", "Faixa no cruzamento, {0}") : LOCTEXT("FaixaMeio", "Faixa no meio da rua, {0}"), CostText)
				: Check.Reason;
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			Edge = City.IsReady() ? PickRoad(City, Cursor) : FRoadEdgeId();
			if (!Edge.IsSet())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
			Along = RoadGeometry::Closest(E.Points, Cursor.WorldM).Along;
			bAtNode = Along < FCmdToggleCrossing::NodeReachM || Along > E.Length - FCmdToggleCrossing::NodeReachM;
			Check = Sim.Preview(FCmdToggleCrossing(Edge, Along));
			CostText = MoneyText(City, Check.Cost);
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E.Points, bAtNode ? (Along < E.Length * 0.5 ? FMath::Min(8.0, E.Length * 0.3) : FMath::Max(E.Length - 8.0, E.Length * 0.7)) : Along);
			const FVector2D Across(-P.Tangent.Y, P.Tangent.X);
			const double Half = Sim.GetData().Roads.Types.IsValidIndex(E.Type) ? Sim.GetData().Roads.Types[E.Type].WidthM * 0.5 : 4.0;
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			Shapes.Add({ { P.Point - Across * Half, P.Point + Across * Half }, 3.0, Check.bOk ? Visual.CursorColors[static_cast<int32>(EQuadraTool::Crossing)] : Visual.PreviewBad });
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!Edge.IsSet())
			{
				return;
			}
			if (!Check.bOk)
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			City.Enqueue(MakeUnique<FCmdToggleCrossing>(Edge, Along));
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		FRoadEdgeId Edge;
		double Along = 0.0;
		bool bAtNode = false;
		FCommandResult Check;
		FText CostText;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Ponto de ônibus (M16): clique na calçada para pôr; clique num ponto para tirar. */
	class FBusStopTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::BusStop; }
		virtual FText GetName() const override { return LOCTEXT("PontoOnibus", "Ponto de ônibus"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (Existing != INDEX_NONE)
			{
				return LOCTEXT("PontoTirar", "Ponto de ônibus: clique para tirar (as linhas que passam nele ficam sem ele)");
			}
			if (!bHasSpot)
			{
				return Reason.IsEmpty() ? LOCTEXT("PontoComo", "Ponto de ônibus: aponte para a calçada de uma rua e clique") : Reason;
			}
			return FText::Format(LOCTEXT("PontoCusto", "Ponto de ônibus, {0}"), CostText);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			Existing = INDEX_NONE;
			bHasSpot = false;
			Reason = FText::GetEmpty();
			if (!City.IsReady() || !Cursor.bOnGround)
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			Existing = Sim.GetTransit().FindStopNear(Cursor.WorldM, 8.0);
			if (Existing != INDEX_NONE)
			{
				const FVector2D P = Sim.GetTransit().GetStop(Existing).Point;
				Shapes.Add({ { P - FVector2D(2.5, 0.0), P + FVector2D(2.5, 0.0) }, 5.0, Visual.PreviewBad });
				return;
			}
			FRoadEdgeId Edge;
			double Along = 0.0;
			int8 Side = 1;
			if (!FCmdPlaceBusStop::Locate(Sim, Cursor.WorldM, Edge, Along, Side, Reason))
			{
				return;
			}
			const FCommandResult Check = Sim.Preview(FCmdPlaceBusStop(Cursor.WorldM));
			bHasSpot = Check.bOk;
			Reason = Check.Reason;
			CostText = MoneyText(City, Check.Cost);
			const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E.Points, Along);
			const FVector2D Right(P.Tangent.Y, -P.Tangent.X);
			const double Half = Sim.GetData().Roads.Types.IsValidIndex(E.Type) ? Sim.GetData().Roads.Types[E.Type].WidthM * 0.5 : 4.0;
			const FVector2D Curb = P.Point + Right * (Half + 1.0) * Side;
			Shapes.Add({ { Curb - P.Tangent * 3.0, Curb + P.Tangent * 3.0 }, 2.0, Check.bOk ? Visual.CursorColors[static_cast<int32>(EQuadraTool::BusStop)] : Visual.PreviewBad });
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (Existing != INDEX_NONE)
			{
				City.Enqueue(MakeUnique<FCmdRemoveBusStop>(Existing));
				return;
			}
			if (!bHasSpot)
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			City.Enqueue(MakeUnique<FCmdPlaceBusStop>(Cursor.WorldM));
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		int32 Existing = INDEX_NONE;
		bool bHasSpot = false;
		FText Reason;
		FText CostText;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Linha de ônibus (M16): clique nos pontos na ordem; clique de novo no último para criar. O painel embaixo mexe nas linhas. */
	class FBusLineTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::BusLine; }
		virtual FText GetName() const override { return LOCTEXT("LinhaOnibus", "Linha de ônibus"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (Picked.Num() == 0)
			{
				return LOCTEXT("LinhaComo", "Linha de ônibus: clique nos pontos na ordem; clique de novo no último para criar. Botão direito desiste.");
			}
			if (Picked.Num() < 2)
			{
				return LOCTEXT("LinhaMais", "Linha de ônibus: escolha o próximo ponto");
			}
			return Check.bOk
				? FText::Format(LOCTEXT("LinhaPronta", "Linha com {0} pontos e {1} ônibus: clique de novo no último ponto para criar ({2})"), Picked.Num(), Buses, CostText)
				: FText::Format(LOCTEXT("LinhaNao", "Linha com {0} pontos: {1}"), Picked.Num(), Check.Reason);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			Hovered = INDEX_NONE;
			if (!City.IsReady())
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			const FTransitSystem& Transit = Sim.GetTransit();
			Picked.RemoveAll([&Transit](int32 Stop) { return !Transit.IsStopAlive(Stop); });
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			const FLinearColor Color = Visual.CursorColors[static_cast<int32>(EQuadraTool::BusLine)];
			Hovered = Cursor.bOnGround ? Transit.FindStopNear(Cursor.WorldM, 14.0) : INDEX_NONE;
			if (Picked.Num() >= 2)
			{
				Check = Sim.Preview(FCmdCreateBusLine(Picked, Buses));
				CostText = MoneyText(City, Check.Cost);
			}
			TArray<FVector2D> Path;
			for (const int32 Stop : Picked)
			{
				Path.Add(Transit.GetStop(Stop).Point);
			}
			if (Hovered != INDEX_NONE && !Picked.Contains(Hovered))
			{
				Path.Add(Transit.GetStop(Hovered).Point);
			}
			else if (Cursor.bOnGround && Picked.Num() > 0 && Hovered == INDEX_NONE)
			{
				Path.Add(Cursor.WorldM);
			}
			if (Path.Num() >= 2)
			{
				Shapes.Add({ Path, 2.0, Color });
			}
			for (const FVector2D& P : Path)
			{
				Shapes.Add({ { P - FVector2D(2.0, 0.0), P + FVector2D(2.0, 0.0) }, 4.0, Color });
			}
			// Todos os pontos da cidade aparecem, para dar onde clicar.
			for (int32 i = 0; i < Transit.NumStopSlots(); ++i)
			{
				if (Transit.IsStopAlive(i) && !Picked.Contains(i))
				{
					const FVector2D P = Transit.GetStop(i).Point;
					Shapes.Add({ { P - FVector2D(1.5, 0.0), P + FVector2D(1.5, 0.0) }, 3.0, i == Hovered ? Color : Visual.PreviewOk });
				}
			}
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (Hovered == INDEX_NONE)
			{
				return;
			}
			if (Picked.Num() >= 2 && Hovered == Picked.Last())
			{
				if (!Check.bOk)
				{
					City.PlaySound(EQuadraSound::Refused);
					return;
				}
				City.Enqueue(MakeUnique<FCmdCreateBusLine>(Picked, Buses));
				Picked.Reset();
				return;
			}
			if (Picked.Contains(Hovered))
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			Picked.Add(Hovered);
		}

		virtual bool OnCancel() override
		{
			const bool bHad = Picked.Num() > 0;
			Picked.Reset();
			return bHad;
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		TArray<int32> Picked;
		int32 Hovered = INDEX_NONE;
		int32 Buses = 2;
		FCommandResult Check;
		FText CostText;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Pedágio (M18): clique na estrada para pôr a cabine; clique onde já tem para tirar. */
	class FTollTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Toll; }
		virtual FText GetName() const override { return LOCTEXT("Pedagio", "Pedágio"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (!bHasSpot)
			{
				return Reason.IsEmpty() ? LOCTEXT("PedagioComo", "Pedágio: clique na estrada para pôr a cabine; clique onde já tem para tirar. Quem passa paga, e a cabine tem fila.") : Reason;
			}
			return bRemove ? LOCTEXT("PedagioTirar", "Pedágio: clique para tirar a cabine deste trecho")
				: FText::Format(LOCTEXT("PedagioCusto", "Pedágio: cabine aqui, {0}"), CostText);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			bHasSpot = false;
			Reason = FText::GetEmpty();
			if (!City.IsReady() || !Cursor.bOnGround)
			{
				return;
			}
			const FCitySimulation& Sim = City.GetSim();
			FRoadEdgeId Edge;
			double Along = 0.0;
			if (!FCmdToggleToll::Locate(Sim, Cursor.WorldM, Edge, Along, Reason))
			{
				return;
			}
			const FCommandResult Check = Sim.Preview(FCmdToggleToll(Cursor.WorldM));
			bHasSpot = Check.bOk;
			Reason = Check.Reason;
			bRemove = FCmdToggleToll::HasBooth(Sim, Edge);
			CostText = MoneyText(City, Check.Cost);
			const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E.Points, Along);
			const FVector2D Across(-P.Tangent.Y, P.Tangent.X);
			const double Half = Sim.GetData().Roads.Types.IsValidIndex(E.Type) ? Sim.GetData().Roads.Types[E.Type].WidthM * 0.5 : 4.0;
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			Shapes.Add({ { P.Point - Across * (Half + 1.0), P.Point + Across * (Half + 1.0) }, 3.0, bRemove ? Visual.PreviewBad : Visual.CursorColors[static_cast<int32>(EQuadraTool::Toll)] });
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!bHasSpot)
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			City.Enqueue(MakeUnique<FCmdToggleToll>(Cursor.WorldM));
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		bool bHasSpot = false;
		bool bRemove = false;
		FText Reason;
		FText CostText;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Condomínio (M18): arraste a área; o muro fica no contorno e a portaria onde a rua cruza. O painel embaixo mexe nos condomínios. */
	class FCondoTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Condo; }
		virtual FText GetName() const override { return LOCTEXT("Condominio", "Condomínio"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (!bDragging)
			{
				return LOCTEXT("CondominioComo", "Condomínio: arraste a área; a borda encosta na calçada da rua mais perto. Dentro só mora média e alta, com segurança e coleta pagas pela mensalidade. Botão direito desiste.");
			}
			return Check.bOk ? FText::Format(LOCTEXT("CondominioCusto", "Condomínio de {0} x {1}: solte para construir o muro, {2}"), Meters(Area.GetSize().X), Meters(Area.GetSize().Y), CostText)
				: Check.Reason;
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			if (!City.IsReady() || !bDragging || !Cursor.bOnGround)
			{
				return;
			}
			Box = FBox2D(FVector2D(FMath::Min(Start.X, Cursor.WorldM.X), FMath::Min(Start.Y, Cursor.WorldM.Y)),
				FVector2D(FMath::Max(Start.X, Cursor.WorldM.X), FMath::Max(Start.Y, Cursor.WorldM.Y)));
			Check = City.GetSim().Preview(FCmdCreateCondo(Box));
			CostText = MoneyText(City, Check.Cost);
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			const FLinearColor Color = Check.bOk ? Visual.CursorColors[static_cast<int32>(EQuadraTool::Condo)] : Visual.PreviewBad;
			Area = FCmdCreateCondo::Snap(City.GetSim(), Box);
			const FVector2D A = Area.Min, C = Area.Max, B(C.X, A.Y), D(A.X, C.Y);
			Shapes.Add({ { A, B, C, D, A }, 1.5, Color });
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (Cursor.bOnGround)
			{
				Start = Cursor.WorldM;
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
			if (!Check.bOk)
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			City.Enqueue(MakeUnique<FCmdCreateCondo>(Box));
		}

		virtual bool OnCancel() override
		{
			const bool bWas = bDragging;
			bDragging = false;
			return bWas;
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		bool bDragging = false;
		FVector2D Start = FVector2D::ZeroVector;
		FBox2D Box = FBox2D(ForceInit);
		FBox2D Area = FBox2D(ForceInit);
		FCommandResult Check;
		FText CostText;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Ciclo 16: arrasta a área de um distrito novo; os que já existem aparecem contornados. */
	class FWardTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Ward; }
		virtual FText GetName() const override { return LOCTEXT("Distrito", "Distrito"); }
		virtual bool UsesCellCursor() const override { return false; }

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (!bDragging)
			{
				return LOCTEXT("DistritoComo2", "Distrito: arraste a área (começando dentro de um distrito, a área entra nele). Imposto e políticas ficam no painel do Governo. Botão direito desiste.");
			}
			if (!Check.bOk)
			{
				return Check.Reason;
			}
			return Target == INDEX_NONE ? FText::Format(LOCTEXT("DistritoArea", "Distrito de {0} x {1}: solte para criar"), Meters(Box.GetSize().X), Meters(Box.GetSize().Y))
				: FText::Format(LOCTEXT("DistritoSomaArea", "Mais {0} x {1} no distrito {2}: solte para somar"), Meters(Box.GetSize().X), Meters(Box.GetSize().Y), TargetNumber);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			Shapes.Reset();
			if (!City.IsReady())
			{
				return;
			}
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			const FLinearColor Color = Visual.CursorColors[static_cast<int32>(EQuadraTool::Ward)];
			auto Outline = [this](const FBox2D& Area, const FLinearColor& InColor)
			{
				const FVector2D A = Area.Min, C = Area.Max, B(C.X, A.Y), D(A.X, C.Y);
				Shapes.Add({ { A, B, C, D, A }, 1.5, InColor });
			};
			const FCityWards& Wards = City.GetSim().GetWards();
			for (int32 W = 0; W < Wards.NumSlots(); ++W)
			{
				for (const FBox2D& Area : Wards.IsAlive(W) ? Wards.Get(W).Areas : TArray<FBox2D>())
				{
					Outline(Area, Color.CopyWithNewOpacity(0.6f));
				}
			}
			if (!bDragging || !Cursor.bOnGround)
			{
				return;
			}
			Box = FBox2D(FVector2D(FMath::Min(Start.X, Cursor.WorldM.X), FMath::Min(Start.Y, Cursor.WorldM.Y)),
				FVector2D(FMath::Max(Start.X, Cursor.WorldM.X), FMath::Max(Start.Y, Cursor.WorldM.Y)));
			Check = City.GetSim().Preview(FCmdDrawWard(Box, Target));
			Outline(Box, Check.bOk ? Color : Visual.PreviewBad);
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (Cursor.bOnGround && City.IsReady())
			{
				Start = Cursor.WorldM;
				bDragging = true;
				// Começou dentro de um distrito: a área nova entra nele.
				Target = City.GetSim().GetWards().Find(Start);
				TargetNumber = Target != INDEX_NONE ? City.GetSim().GetWards().Get(Target).Number : 0;
			}
		}

		virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!bDragging)
			{
				return;
			}
			bDragging = false;
			if (!Check.bOk)
			{
				City.PlaySound(EQuadraSound::Refused);
				return;
			}
			City.Enqueue(MakeUnique<FCmdDrawWard>(Box, Target));
		}

		virtual bool OnCancel() override
		{
			const bool bWas = bDragging;
			bDragging = false;
			return bWas;
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		bool bDragging = false;
		FVector2D Start = FVector2D::ZeroVector;
		FBox2D Box = FBox2D(ForceInit);
		int32 Target = INDEX_NONE;
		int32 TargetNumber = 0;
		FCommandResult Check;
		TArray<FQuadraPreviewShape> Shapes;
	};

	/** Bairro inteiro: escolhe o molde, arrasta a área, vê as ruas e o custo, e solta para construir. */
	class FDistrictTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::District; }
		virtual FText GetName() const override { return LOCTEXT("Bairro", "Bairro"); }
		virtual bool UsesCellCursor() const override { return !bDragging; }
		virtual FDistrictRequest* DistrictOptions() override { return &Options; }

		virtual bool SelectType(const FString& Id, const FCitySimulation& Sim) override
		{
			const int32 Found = FindDistrictLayout(Id);
			if (Found == INDEX_NONE)
			{
				return false;
			}
			Options.Layout = static_cast<EDistrictLayout>(Found);
			bDirty = true;
			return true;
		}
		virtual FString GetTypeId(const FCitySimulation& Sim) const override { return DistrictLayoutId(Options.Layout); }

		virtual void OnToolKey(EQuadraAction Action) override
		{
			if (Action == EQuadraAction::NextType)
			{
				Options.Layout = static_cast<EDistrictLayout>((static_cast<int32>(Options.Layout) + 1) % DistrictLayoutCount);
				bDirty = true;
			}
		}

		virtual FText GetStatus(const FQuadraCursor& Cursor) const override
		{
			if (!bDragging)
			{
				return FText::Format(LOCTEXT("BairroComo", "Bairro ({0}): clique e arraste a área; o painel ao lado muda quarteirão, vias e giro"), LayoutName(Options.Layout));
			}
			return FText::Format(LOCTEXT("BairroPrevia", "Bairro ({0}): {1} ruas, {2}; {3} recusadas (em vermelho). Solte para construir"),
				LayoutName(Options.Layout), Plan.Accepted, MoneyText(*CityForText, Plan.Cost), Plan.Pieces.Num() - Plan.Accepted);
		}

		virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			CityForText = &City;
			if (!City.IsReady())
			{
				return;
			}
			const FCityData& Data = City.GetSim().GetData();
			if (!Data.Roads.Types.IsValidIndex(Options.MainType) || !Data.Roads.Types.IsValidIndex(Options.LocalType))
			{
				// Padrão: avenida nas principais, rua nas locais.
				Options.MainType = FMath::Max(0, Data.Roads.FindType(TEXT("avenida")));
				Options.LocalType = FMath::Max(0, Data.Roads.FindType(TEXT("rua")));
			}
			if (!bDragging || !Cursor.bOnGround)
			{
				return;
			}
			const FVector2D Min(FMath::Min(Start.X, Cursor.WorldM.X), FMath::Min(Start.Y, Cursor.WorldM.Y));
			const FVector2D Max(FMath::Max(Start.X, Cursor.WorldM.X), FMath::Max(Start.Y, Cursor.WorldM.Y));
			const FVector2D Center = (Min + Max) * 0.5;
			const FVector2D Half = (Max - Min) * 0.5;
			// A prévia planeja todas as ruas: só refaz quando a área mudou de verdade.
			if (!bDirty && FVector2D::Distance(Center, Options.Center) < 4.0 && FVector2D::Distance(Half, Options.HalfSize) < 4.0)
			{
				return;
			}
			Options.Center = Center;
			Options.HalfSize = Half;
			Options.Seed = static_cast<int32>(GetTypeHash(FIntPoint(FMath::RoundToInt32(Center.X), FMath::RoundToInt32(Center.Y))));
			bDirty = false;
			Plan = Half.X >= Options.BlockM * 0.5 && Half.Y >= Options.BlockM * 0.5 ? FDistrictGenerator::Plan(City.GetSim(), Options) : FDistrictPlan();
			const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
			Shapes.Reset();
			for (const FDistrictPiece& Piece : Plan.Pieces)
			{
				const int32 Type = Piece.Request.Type;
				const double Width = Data.Roads.Types.IsValidIndex(Type) ? Data.Roads.Types[Type].WidthM : 8.0;
				TArray<FVector2D> Points = Piece.Plan.Points.Num() >= 2 ? Piece.Plan.Points : TArray<FVector2D>{ Piece.Request.From, Piece.Request.To };
				Shapes.Add({ MoveTemp(Points), Width, Piece.Plan.bOk ? Visual.PreviewOk : Visual.PreviewBad });
			}
			// Contorno da área no giro escolhido (o molde gira em volta do meio).
			const double A = FMath::DegreesToRadians(Options.AngleDeg);
			auto Corner = [&](double X, double Y) { return Center + FVector2D(X * FMath::Cos(A) - Y * FMath::Sin(A), X * FMath::Sin(A) + Y * FMath::Cos(A)); };
			Shapes.Add({ { Corner(-Half.X, -Half.Y), Corner(Half.X, -Half.Y), Corner(Half.X, Half.Y), Corner(-Half.X, Half.Y), Corner(-Half.X, -Half.Y) }, 1.0,
				Visual.CursorColors[static_cast<int32>(EQuadraTool::District)] });
		}

		virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!Cursor.bOnGround)
			{
				return;
			}
			bDragging = true;
			bDirty = true;
			Start = Cursor.WorldM;
			Plan = FDistrictPlan();
			Shapes.Reset();
		}

		virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			if (!bDragging)
			{
				return;
			}
			bDragging = false;
			if (Plan.Accepted == 0)
			{
				City.PlaySound(EQuadraSound::Refused);
			}
			else
			{
				City.Enqueue(MakeUnique<FCmdBuildDistrict>(Options));
			}
			Shapes.Reset();
			Plan = FDistrictPlan();
		}

		virtual bool OnCancel() override
		{
			const bool bWas = bDragging;
			bDragging = false;
			Shapes.Reset();
			Plan = FDistrictPlan();
			return bWas;
		}

		virtual void GetPreview(FQuadraToolPreview& Out) const override { Out.Shapes.Append(Shapes); }

	private:
		FDistrictRequest Options;
		FDistrictPlan Plan;
		FVector2D Start = FVector2D::ZeroVector;
		bool bDragging = false;
		bool bDirty = true;
		const UQuadraCitySubsystem* CityForText = nullptr;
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
	case EQuadraTool::Land:
		return MakeUnique<FLandTool>();
	case EQuadraTool::Oneway:
		return MakeUnique<FOnewayTool>();
	case EQuadraTool::Control:
		return MakeUnique<FControlTool>();
	case EQuadraTool::Crossing:
		return MakeUnique<FCrossingTool>();
	case EQuadraTool::District:
		return MakeUnique<FDistrictTool>();
	case EQuadraTool::BusStop:
		return MakeUnique<FBusStopTool>();
	case EQuadraTool::BusLine:
		return MakeUnique<FBusLineTool>();
	case EQuadraTool::Toll:
		return MakeUnique<FTollTool>();
	case EQuadraTool::Condo:
		return MakeUnique<FCondoTool>();
	case EQuadraTool::Ward:
		return MakeUnique<FWardTool>();
	default:
		return MakeUnique<FSelectTool>();
	}
}

#undef LOCTEXT_NAMESPACE
