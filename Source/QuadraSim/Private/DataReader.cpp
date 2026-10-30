#include "DataReader.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FDataReader::FDataReader(const FString& InFileName, TArray<FString>& InErrors)
	: FileName(InFileName)
	, Errors(InErrors)
	, InitialErrorCount(InErrors.Num())
{
}

TSharedPtr<FJsonObject> FDataReader::ParseFile(const FString& FullPath)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FullPath))
	{
		Error(TEXT(""), FString::Printf(TEXT("arquivo não encontrado (%s)"), *FullPath));
		return nullptr;
	}
	return ParseText(Text);
}

TSharedPtr<FJsonObject> FDataReader::ParseText(const FString& Text)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		Error(TEXT(""), FString::Printf(TEXT("JSON inválido: %s"), *Reader->GetErrorMessage()));
		return nullptr;
	}
	return Root;
}

TSharedPtr<FJsonValue> FDataReader::FindField(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, EJson Expected, const TCHAR* ExpectedName)
{
	const FString FieldPath = Join(Path, Name);
	if (!Parent.IsValid())
	{
		return nullptr;
	}
	const TSharedPtr<FJsonValue> Value = Parent->TryGetField(FString(Name));
	if (!Value.IsValid() || Value->Type == EJson::None)
	{
		Error(FieldPath, TEXT("campo obrigatório faltando"));
		return nullptr;
	}
	if (Value->Type != Expected)
	{
		Error(FieldPath, FString::Printf(TEXT("esperado %s"), ExpectedName));
		return nullptr;
	}
	return Value;
}

bool FDataReader::Object(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, TSharedPtr<FJsonObject>& Out)
{
	const TSharedPtr<FJsonValue> Value = FindField(Parent, Path, Name, EJson::Object, TEXT("objeto"));
	Out = Value.IsValid() ? Value->AsObject() : nullptr;
	return Out.IsValid();
}

bool FDataReader::Array(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, int32 MinCount, int32 MaxCount, TArray<TSharedPtr<FJsonValue>>& Out)
{
	Out.Reset();
	const TSharedPtr<FJsonValue> Value = FindField(Parent, Path, Name, EJson::Array, TEXT("lista"));
	if (!Value.IsValid())
	{
		return false;
	}
	Out = Value->AsArray();
	if (Out.Num() < MinCount || Out.Num() > MaxCount)
	{
		Error(Join(Path, Name), FString::Printf(TEXT("esperado de %d a %d itens, veio %d"), MinCount, MaxCount, Out.Num()));
		return false;
	}
	return true;
}

bool FDataReader::Number(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, double Min, double Max, double& Out)
{
	const TSharedPtr<FJsonValue> Value = FindField(Parent, Path, Name, EJson::Number, TEXT("número"));
	if (!Value.IsValid())
	{
		return false;
	}
	const double Read = Value->AsNumber();
	if (Read < Min || Read > Max)
	{
		Error(Join(Path, Name), FString::Printf(TEXT("fora da faixa [%g, %g], veio %g"), Min, Max, Read));
		return false;
	}
	Out = Read;
	return true;
}

bool FDataReader::Integer(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, int64 Min, int64 Max, int64& Out)
{
	double Read = 0.0;
	if (!Number(Parent, Path, Name, static_cast<double>(Min), static_cast<double>(Max), Read))
	{
		return false;
	}
	if (FMath::Frac(Read) != 0.0)
	{
		Error(Join(Path, Name), FString::Printf(TEXT("esperado número inteiro, veio %g"), Read));
		return false;
	}
	Out = static_cast<int64>(Read);
	return true;
}

bool FDataReader::Integer32(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, int32 Min, int32 Max, int32& Out)
{
	int64 Read = 0;
	if (!Integer(Parent, Path, Name, Min, Max, Read))
	{
		return false;
	}
	Out = static_cast<int32>(Read);
	return true;
}

bool FDataReader::Bool(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, bool& Out)
{
	const TSharedPtr<FJsonValue> Value = FindField(Parent, Path, Name, EJson::Boolean, TEXT("true ou false"));
	if (!Value.IsValid())
	{
		return false;
	}
	Out = Value->AsBool();
	return true;
}

bool FDataReader::String(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, FString& Out)
{
	const TSharedPtr<FJsonValue> Value = FindField(Parent, Path, Name, EJson::String, TEXT("texto"));
	if (!Value.IsValid())
	{
		return false;
	}
	const FString Read = Value->AsString();
	if (Read.TrimStartAndEnd().IsEmpty())
	{
		Error(Join(Path, Name), TEXT("texto vazio"));
		return false;
	}
	Out = Read;
	return true;
}

bool FDataReader::Color(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, FLinearColor& Out)
{
	FString Read;
	if (!String(Parent, Path, Name, Read))
	{
		return false;
	}
	bool bValid = Read.StartsWith(TEXT("#")) && (Read.Len() == 7 || Read.Len() == 9);
	for (int32 i = 1; bValid && i < Read.Len(); ++i)
	{
		bValid = FChar::IsHexDigit(Read[i]);
	}
	if (!bValid)
	{
		Error(Join(Path, Name), FString::Printf(TEXT("esperado cor #RRGGBB ou #RRGGBBAA, veio \"%s\""), *Read));
		return false;
	}
	Out = FLinearColor(FColor::FromHex(Read));
	return true;
}

bool FDataReader::ColorList(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, int32 MinCount, TArray<FLinearColor>& Out)
{
	Out.Reset();
	TArray<FString> Items;
	if (!StringList(Parent, Path, Name, MinCount, Items))
	{
		return false;
	}
	bool bAll = true;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FString& Read = Items[i];
		bool bValid = Read.StartsWith(TEXT("#")) && (Read.Len() == 7 || Read.Len() == 9);
		for (int32 c = 1; bValid && c < Read.Len(); ++c)
		{
			bValid = FChar::IsHexDigit(Read[c]);
		}
		if (!bValid)
		{
			Error(Index(Join(Path, Name), i), FString::Printf(TEXT("esperado cor #RRGGBB ou #RRGGBBAA, veio \"%s\""), *Read));
			bAll = false;
			continue;
		}
		Out.Add(FLinearColor(FColor::FromHex(Read)));
	}
	return bAll;
}

bool FDataReader::StringList(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, int32 MinCount, TArray<FString>& Out)
{
	Out.Reset();
	TArray<TSharedPtr<FJsonValue>> Items;
	if (!Array(Parent, Path, Name, MinCount, MAX_int32, Items))
	{
		return false;
	}
	bool bOk = true;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		FString Item;
		if (!Items[i].IsValid() || Items[i]->Type != EJson::String || !Items[i]->TryGetString(Item) || Item.IsEmpty())
		{
			Error(Index(Join(Path, Name), i), TEXT("esperado texto"));
			bOk = false;
			continue;
		}
		Out.Add(Item);
	}
	return bOk;
}

void FDataReader::OnlyFields(const TSharedPtr<FJsonObject>& Obj, const FString& Path, std::initializer_list<const TCHAR*> Allowed)
{
	if (!Obj.IsValid())
	{
		return;
	}
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
	{
		bool bKnown = false;
		for (const TCHAR* Name : Allowed)
		{
			if (Pair.Key == Name)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			Error(Join(Path, *Pair.Key), TEXT("campo desconhecido (nome digitado errado?)"));
		}
	}
}

void FDataReader::Error(const FString& Path, const FString& Message)
{
	Errors.Add(Path.IsEmpty()
		? FString::Printf(TEXT("%s: %s"), *FileName, *Message)
		: FString::Printf(TEXT("%s: %s: %s"), *FileName, *Path, *Message));
}

int32 FDataReader::ErrorCount() const
{
	return Errors.Num() - InitialErrorCount;
}

FString FDataReader::Join(const FString& Path, const TCHAR* Field)
{
	return Path.IsEmpty() ? FString(Field) : Path + TEXT(".") + Field;
}

FString FDataReader::Index(const FString& Path, int32 InIndex)
{
	return FString::Printf(TEXT("%s[%d]"), *Path, InIndex);
}
