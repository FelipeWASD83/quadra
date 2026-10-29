#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace QuadraTest
{
	FString FixtureDirectory()
	{
		return FPaths::Combine(FPaths::ProjectDir(), TEXT("Source/QuadraSim/Private/Tests/Dados"));
	}

	FString FixtureGeneralText()
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *FPaths::Combine(FixtureDirectory(), TEXT("geral.json")));
		return Text;
	}

	FCityData LoadFixture(FAutomationTestBase& Test)
	{
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FixtureDirectory(), Data, Errors))
		{
			Test.AddError(FString::Printf(TEXT("dados de teste não carregaram: %s"), *FString::Join(Errors, TEXT(" | "))));
		}
		return Data;
	}

	FString MutateGeneral(TFunctionRef<void(const TSharedPtr<FJsonObject>& Root)> Change)
	{
		TSharedPtr<FJsonObject> Root;
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FixtureGeneralText()), Root);
		Change(Root);
		FString Out;
		FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Out));
		return Out;
	}

	bool AnyErrorContains(const TArray<FString>& Errors, const FString& Fragment)
	{
		return Errors.ContainsByPredicate([&Fragment](const FString& Line) { return Line.Contains(Fragment); });
	}
}

#endif
