#include "QuadraFormat.h"

#define LOCTEXT_NAMESPACE "Quadra.Formato"

namespace QuadraFormat
{
	FText Integer(int64 Value)
	{
		return FText::AsNumber(Value);
	}

	FText Money(int64 Value, const FString& Currency)
	{
		const FText Symbol = FText::AsCultureInvariant(Currency);
		return Value < 0
			? FText::Format(LOCTEXT("DinheiroNegativo", "-{0} {1}"), Symbol, FText::AsNumber(-Value))
			: FText::Format(LOCTEXT("Dinheiro", "{0} {1}"), Symbol, FText::AsNumber(Value));
	}

	FText Date(const FDateTime& Date)
	{
		// A data do jogo não tem fuso: o fuso invariante impede a conversão para a hora local.
		return FText::AsDate(Date, EDateTimeStyle::Medium, FText::GetInvariantTimeZone());
	}

	FText ShortDate(const FDateTime& Date)
	{
		return FText::AsDate(Date, EDateTimeStyle::Short, FText::GetInvariantTimeZone());
	}

	FText FileTime(const FDateTime& Utc)
	{
		return FText::AsDateTime(Utc, EDateTimeStyle::Short, EDateTimeStyle::Short);
	}

	FText Percent(double Fraction)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		return FText::AsPercent(Fraction, &Options);
	}

	FText Speed(double Multiplier)
	{
		// Abaixo de 10x mostra uma casa (a velocidade de verdade pode ser 2,4x); de 10x para cima, inteiro.
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Multiplier < 10.0 ? 1 : 0;
		return FText::Format(LOCTEXT("Velocidade", "{0}x"), FText::AsNumber(Multiplier, &Options));
	}

	FText SpeedWithReal(double Requested, double Effective)
	{
		return FText::Format(LOCTEXT("VelocidadeReal", "{0} (real {1})"), Speed(Requested), Speed(Effective));
	}

	bool IsSpeedBehind(double Requested, double Effective)
	{
		return Requested > 0.0 && Effective < Requested * 0.9;
	}
}

#undef LOCTEXT_NAMESPACE
