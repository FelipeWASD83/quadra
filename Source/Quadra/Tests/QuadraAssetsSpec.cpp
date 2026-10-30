#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "QuadraCitySubsystem.h"
#include "QuadraConfig.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

BEGIN_DEFINE_SPEC(FQuadraAssetsSpec, "Quadra.Jogo.Assets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
	/** Cópia do Data/ numa pasta temporária, com o assets.json trocado. */
	FString CopyWithAssets(const FString& AssetsText)
	{
		const FString From = UQuadraCitySubsystem::DataDirectory();
		const FString To = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TesteAssets"));
		IFileManager::Get().DeleteDirectory(*To, false, true);
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *FPaths::Combine(From, TEXT("*.json")), true, false);
		for (const FString& File : Files)
		{
			IFileManager::Get().Copy(*FPaths::Combine(To, File), *FPaths::Combine(From, File));
		}
		FFileHelper::SaveStringToFile(AssetsText, *FPaths::Combine(To, TEXT("assets.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		return To;
	}

	FString AssetsWith(const FString& CarMesh, const FString& Extra = FString())
	{
		FString Real;
		FFileHelper::LoadFileToString(Real, *FPaths::Combine(UQuadraCitySubsystem::DataDirectory(), TEXT("assets.json")));
		// A vaga do carro é a primeira "malha" do arquivo.
		const int32 At = Real.Find(TEXT("\"malha\": \"\""));
		Real = Real.Left(At) + FString::Printf(TEXT("\"malha\": \"%s\""), *CarMesh) + Real.Mid(At + 11);
		if (!Extra.IsEmpty())
		{
			Real = Real.Replace(TEXT("\"pedestre\":"), *(Extra + TEXT(",\n\t\"pedestre\":")));
		}
		return Real;
	}
END_DEFINE_SPEC(FQuadraAssetsSpec)

void FQuadraAssetsSpec::Define()
{
	It(TEXT("o assets.json de verdade tem todas as vagas, vazias"), [this]()
	{
		FQuadraPresentationConfig Config;
		TArray<FString> Errors;
		TestTrue(TEXT("carrega"), FQuadraPresentationConfig::LoadFromDirectory(UQuadraCitySubsystem::DataDirectory(), Config, Errors));
		for (const FString& Error : Errors)
		{
			AddError(Error);
		}
		TestEqual(TEXT("uma vaga por tipo de veículo"), Config.Assets.Vehicles.Num(), Config.Visual.VehicleKinds.Num());
		TestEqual(TEXT("uma vaga por espécie de árvore"), Config.Assets.Trees.Num(), Config.Visual.TreeKinds.Num());
		TestEqual(TEXT("uma vaga por faixa de música"), Config.Assets.Music.Num(), Config.Audio.Tracks.Num());
		TestTrue(TEXT("vaga de prédio"), Config.Assets.Buildings.Num() > 10);
		bool bAllEmpty = !Config.Assets.Pedestrian.HasMesh();
		for (const TPair<FString, FQuadraAssetSlot>& Pair : Config.Assets.Vehicles)
		{
			bAllEmpty &= !Pair.Value.HasMesh();
		}
		TestTrue(TEXT("tudo gerado por código (vagas vazias)"), bAllEmpty);
	});

	It(TEXT("vaga com malha da engine troca o asset sem mexer em código"), [this]()
	{
		FQuadraPresentationConfig Config;
		TArray<FString> Errors;
		const FString Folder = CopyWithAssets(AssetsWith(TEXT("/Engine/BasicShapes/Cone.Cone")));
		TestTrue(TEXT("carrega com a vaga preenchida"), FQuadraPresentationConfig::LoadFromDirectory(Folder, Config, Errors));
		const FQuadraAssetSlot* Car = Config.Assets.FindVehicle(TEXT("carro"));
		TestTrue(TEXT("a vaga do carro tem a malha"), Car && Car->Mesh == TEXT("/Engine/BasicShapes/Cone.Cone"));
		UStaticMesh* Mesh = QuadraAssets::LoadMesh(Car);
		TestTrue(TEXT("a malha carrega"), Mesh && Mesh->GetName() == TEXT("Cone"));
		FQuadraAssetSlot Missing;
		Missing.Mesh = TEXT("/Game/NaoExiste/SM_Nada.SM_Nada");
		AddExpectedMessage(TEXT("não carregou"), EAutomationExpectedMessageFlags::Contains, 1);
		TestNull(TEXT("asset que não existe fica no gerado"), QuadraAssets::LoadMesh(&Missing));
		TestNull(TEXT("vaga vazia fica no gerado"), QuadraAssets::LoadMesh(&Config.Assets.Pedestrian));
	});

	It(TEXT("caminho de disco e vaga que não existe são recusados"), [this]()
	{
		FQuadraPresentationConfig Config;
		TArray<FString> Errors;
		const FString Folder = CopyWithAssets(AssetsWith(TEXT("C:/Modelos/carro.fbx")));
		TestFalse(TEXT("caminho de disco recusa"), FQuadraPresentationConfig::LoadFromDirectory(Folder, Config, Errors));
		TestTrue(TEXT("aponta o caminho"), Errors.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("/Game/")); }));
		Errors.Reset();
		const FString Extra = CopyWithAssets(AssetsWith(TEXT(""), TEXT("\t\"helicoptero\": { \"malha\": \"\" }")));
		TestFalse(TEXT("campo a mais recusa"), FQuadraPresentationConfig::LoadFromDirectory(Extra, Config, Errors));
	});

	AfterEach([]()
	{
		IFileManager::Get().DeleteDirectory(*FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TesteAssets")), false, true);
	});
}

#endif
