#include "QuadraText.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"

#define LOCTEXT_NAMESPACE "Quadra.Texto"

const TCHAR* const QuadraText::DataTable = TEXT("QuadraDados");

FText QuadraText::Data(const FString& Key, const FString& Source)
{
	const FStringTableConstPtr Table = FStringTableRegistry::Get().FindStringTable(FName(DataTable));
	FString TableSource;
	if (Table.IsValid() && Table->GetSourceString(Key, TableSource) && TableSource == Source)
	{
		return FText::FromStringTable(FName(DataTable), Key);
	}
	return FText::AsCultureInvariant(Source);
}

FText QuadraText::Name(const TCHAR* File, const FString& Id, const FString& Source)
{
	return Data(FString::Printf(TEXT("%s.%s.nome"), File, *Id), Source);
}

FText QuadraText::Number(int64 Value)
{
	return FText::AsNumber(Value);
}

FText QuadraText::JoinAnd(const TArray<FText>& Items)
{
	if (Items.Num() == 0)
	{
		return FText::GetEmpty();
	}
	if (Items.Num() == 1)
	{
		return Items[0];
	}
	FText Head = Items[0];
	for (int32 i = 1; i < Items.Num() - 1; ++i)
	{
		Head = FText::Format(LOCTEXT("ListaVirgula", "{0}, {1}"), Head, Items[i]);
	}
	return FText::Format(LOCTEXT("ListaE", "{0} e {1}"), Head, Items.Last());
}

#undef LOCTEXT_NAMESPACE
