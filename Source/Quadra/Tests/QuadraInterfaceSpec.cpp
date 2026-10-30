#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "QuadraCitySubsystem.h"
#include "QuadraConfig.h"
#include "QuadraFormat.h"
#include "QuadraUserSettings.h"
#include "CityData.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Misc/Paths.h"

/** Catálogo de menus, idioma e configurações do jogador, sem mundo nem tela. */
BEGIN_DEFINE_SPEC(FQuadraInterfaceSpec, "Quadra.Jogo.Interface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
	FCityData Data;
	FQuadraPresentationConfig Presentation;
END_DEFINE_SPEC(FQuadraInterfaceSpec)

void FQuadraInterfaceSpec::Define()
{
	BeforeEach([this]()
	{
		TArray<FString> Errors;
		const FString Directory = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"));
		FCityData::LoadFromDirectory(Directory, Data, Errors);
		FQuadraPresentationConfig::LoadFromDirectory(Directory, Presentation, Errors);
		TestEqual(FString::Printf(TEXT("Data/ carrega (%s)"), *FString::Join(Errors, TEXT(" | "))), Errors.Num(), 0);
	});

	It(TEXT("velocidade: a de verdade só aparece abaixo de 90% do pedido"), [this]()
	{
		TestFalse(TEXT("49,6x de 50x está em dia"), QuadraFormat::IsSpeedBehind(50.0, 49.6));
		TestTrue(TEXT("23x de 50x está atrasado"), QuadraFormat::IsSpeedBehind(50.0, 23.0));
		TestFalse(TEXT("pausa nunca está atrasada"), QuadraFormat::IsSpeedBehind(0.0, 0.0));
		const FString Text = QuadraFormat::SpeedWithReal(50.0, 23.4).ToString();
		TestTrue(FString::Printf(TEXT("texto com as duas (%s)"), *Text), Text.Contains(TEXT("50x")) && Text.Contains(TEXT("23x")));
		TestTrue(TEXT("abaixo de 10x mostra uma casa"), QuadraFormat::Speed(2.4).ToString().Contains(TEXT("2")) && QuadraFormat::Speed(2.4).ToString().Contains(TEXT("4")));
	});

	It(TEXT("o menus.json monta as categorias e cada item aponta para um tipo que existe"), [this]()
	{
		TestTrue(TEXT("quatro categorias ou mais"), Presentation.Menus.Categories.Num() >= 4);
		TArray<FString> Errors;
		UQuadraCitySubsystem::CrossCheck(Data, Presentation, Errors);
		TestEqual(FString::Printf(TEXT("conferência contra os dados (%s)"), *FString::Join(Errors, TEXT(" | "))), Errors.Num(), 0);
		int32 Items = 0;
		for (const FQuadraMenuCategory& Category : Presentation.Menus.Categories)
		{
			TestTrue(FString::Printf(TEXT("%s tem nome e ícone"), *Category.Id), !Category.Name.IsEmpty() && !Category.Icon.IsEmpty());
			Items += Category.Items.Num();
		}
		TestTrue(FString::Printf(TEXT("itens: %d"), Items), Items >= 10);
	});

	It(TEXT("item de menu com tipo que não existe é recusado na conferência"), [this]()
	{
		FQuadraPresentationConfig Broken = Presentation;
		FQuadraMenuItem Item;
		Item.Id = TEXT("ponte");
		Item.Tool = EQuadraTool::Road;
		Item.Type = TEXT("ponte_suspensa");
		Broken.Menus.Categories[0].Items.Add(Item);
		TArray<FString> Errors;
		UQuadraCitySubsystem::CrossCheck(Data, Broken, Errors);
		TestTrue(TEXT("erro cita o tipo"), Errors.Num() == 1 && Errors[0].Contains(TEXT("ponte_suspensa")));
	});

	It(TEXT("o idioma \"do Windows\" vira um dos dez, e a escolha explícita vale como está"), [this]()
	{
		const FString Auto = FQuadraUserSettings::ResolveLanguage(FString());
		TestTrue(FString::Printf(TEXT("automático é um dos idiomas (%s)"), *Auto), FQuadraUserSettings::Languages().Contains(Auto));
		TestEqual(TEXT("escolhido"), FQuadraUserSettings::ResolveLanguage(TEXT("ja")), FString(TEXT("ja")));
		TestEqual(TEXT("dez idiomas"), FQuadraUserSettings::Languages().Num(), 10);
	});

	It(TEXT("cada idioma tem o .locres compilado (a tradução na tela é conferida pelo roteiro idiomas)"), [this]()
	{
		// Na automação do editor a localização do jogo não carrega; quem prova a tradução na tela é o -QuadraTeste=idiomas.
		for (const FString& Culture : FQuadraUserSettings::Languages())
		{
			const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Localization/Game"), Culture, TEXT("Game.locres"));
			TestTrue(FString::Printf(TEXT("%s compilado (rode o Ferramentas/localizar.ps1)"), *Culture), FPaths::FileExists(Path));
		}
	});

	It(TEXT("teclas trocadas valem por cima do controles.json e o resto fica igual"), [this]()
	{
		FQuadraUserSettings Settings;
		Settings.KeyOverrides.Add(QuadraActionId(EQuadraAction::NextMap), { EKeys::N });
		const FQuadraInputConfig Input = Settings.ApplyInput(Presentation.Input);
		TestTrue(TEXT("mapa em N"), Input.Keys[static_cast<int32>(EQuadraAction::NextMap)] == TArray<FKey>{ EKeys::N });
		TestTrue(TEXT("pausa intacta"), Input.Keys[static_cast<int32>(EQuadraAction::TogglePause)] == Presentation.Input.Keys[static_cast<int32>(EQuadraAction::TogglePause)]);
	});
}

#endif
