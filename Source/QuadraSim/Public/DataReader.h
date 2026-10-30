#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

/**
 * Lê campos de um JSON de dados validando cada um. Campo que falta, que sobra,
 * do tipo errado ou fora da faixa vira uma linha de erro com o arquivo e o
 * caminho ("geral.json: tempo.passos_por_dia: ..."). Quem chama olha
 * ErrorCount() no fim e recusa o arquivo inteiro se houver erro.
 */
class QUADRASIM_API FDataReader
{
public:
	FDataReader(const FString& InFileName, TArray<FString>& InErrors);

	TSharedPtr<FJsonObject> ParseFile(const FString& FullPath);
	TSharedPtr<FJsonObject> ParseText(const FString& Text);

	bool Object(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, TSharedPtr<FJsonObject>& Out);
	bool Array(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, int32 MinCount, int32 MaxCount, TArray<TSharedPtr<FJsonValue>>& Out);
	bool Number(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, double Min, double Max, double& Out);
	bool Integer(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, int64 Min, int64 Max, int64& Out);
	bool Integer32(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, int32 Min, int32 Max, int32& Out);
	bool Bool(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, bool& Out);
	bool String(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, FString& Out);
	/** "#RRGGBB" ou "#RRGGBBAA", em sRGB; devolve a cor já em espaço linear. */
	bool Color(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, FLinearColor& Out);
	bool StringList(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, int32 MinCount, TArray<FString>& Out);
	/** Lista de cores "#RRGGBB", já em espaço linear. */
	bool ColorList(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, int32 MinCount, TArray<FLinearColor>& Out);

	/** Campo fora desta lista é erro: nome digitado errado não pode passar calado. */
	void OnlyFields(const TSharedPtr<FJsonObject>& Obj, const FString& Path, std::initializer_list<const TCHAR*> Allowed);

	void Error(const FString& Path, const FString& Message);
	int32 ErrorCount() const;
	const FString& GetFileName() const { return FileName; }

	static FString Join(const FString& Path, const TCHAR* Field);
	static FString Index(const FString& Path, int32 Index);

private:
	TSharedPtr<FJsonValue> FindField(const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Name, EJson Expected, const TCHAR* ExpectedName);

	FString FileName;
	TArray<FString>& Errors;
	int32 InitialErrorCount;
};
