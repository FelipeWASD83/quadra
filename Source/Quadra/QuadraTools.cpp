#include "QuadraTools.h"
#include "QuadraSimLog.h"

namespace
{
	FString CellText(const FQuadraCursor& Cursor)
	{
		if (!Cursor.bOnGround || !Cursor.bInsideMap)
		{
			return TEXT("fora do mapa");
		}
		return FString::Printf(TEXT("célula %d, %d"), Cursor.Cell.X, Cursor.Cell.Y);
	}

	class FSelectTool final : public FQuadraTool
	{
	public:
		virtual EQuadraTool GetKind() const override { return EQuadraTool::Select; }
		virtual FString GetName() const override { return TEXT("Selecionar"); }
		virtual FString GetStatus(const FQuadraCursor& Cursor) const override
		{
			return FString::Printf(TEXT("Selecionar: %s"), *CellText(Cursor));
		}
		virtual void OnConfirm(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			UE_LOG(LogCity, Log, TEXT("Selecionar: %s, nada construído ali"), *CellText(Cursor));
		}
	};

	/** Ferramenta cujo trabalho chega num marco seguinte: troca de modo e cursor já funcionam. */
	class FPendingTool final : public FQuadraTool
	{
	public:
		FPendingTool(EQuadraTool InKind, const TCHAR* InName, const TCHAR* InMilestone)
			: Kind(InKind), Name(InName), Milestone(InMilestone) {}

		virtual EQuadraTool GetKind() const override { return Kind; }
		virtual FString GetName() const override { return Name; }
		virtual FString GetStatus(const FQuadraCursor& Cursor) const override
		{
			return FString::Printf(TEXT("%s: %s (a ação chega no %s)"), *Name, *CellText(Cursor), *Milestone);
		}
		virtual void OnConfirm(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) override
		{
			UE_LOG(LogCity, Log, TEXT("%s em %s: ação ainda não existe (%s)"), *Name, *CellText(Cursor), *Milestone);
		}

	private:
		EQuadraTool Kind;
		FString Name;
		FString Milestone;
	};
}

TUniquePtr<FQuadraTool> MakeQuadraTool(EQuadraTool Kind)
{
	switch (Kind)
	{
	case EQuadraTool::Road:
		return MakeUnique<FPendingTool>(Kind, TEXT("Estrada"), TEXT("M1"));
	case EQuadraTool::Zone:
		return MakeUnique<FPendingTool>(Kind, TEXT("Zona"), TEXT("M2"));
	case EQuadraTool::Demolish:
		return MakeUnique<FPendingTool>(Kind, TEXT("Demolir"), TEXT("M1"));
	default:
		return MakeUnique<FSelectTool>();
	}
}
