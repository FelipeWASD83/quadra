#include "QuadraFormat.h"

namespace QuadraFormat
{
	FString Integer(int64 Value)
	{
		const bool bNegative = Value < 0;
		FString Digits = FString::Printf(TEXT("%llu"), bNegative ? 0ull - static_cast<uint64>(Value) : static_cast<uint64>(Value));
		FString Out;
		for (int32 i = 0; i < Digits.Len(); ++i)
		{
			if (i > 0 && (Digits.Len() - i) % 3 == 0)
			{
				Out.AppendChar(TEXT('.'));
			}
			Out.AppendChar(Digits[i]);
		}
		return bNegative ? TEXT("-") + Out : Out;
	}

	FString Money(int64 Value, const FString& Currency)
	{
		return Value < 0
			? FString::Printf(TEXT("-%s %s"), *Currency, *Integer(-Value))
			: FString::Printf(TEXT("%s %s"), *Currency, *Integer(Value));
	}

	FString Date(const FDateTime& Date)
	{
		static const TCHAR* Months[12] = {
			TEXT("jan"), TEXT("fev"), TEXT("mar"), TEXT("abr"), TEXT("mai"), TEXT("jun"),
			TEXT("jul"), TEXT("ago"), TEXT("set"), TEXT("out"), TEXT("nov"), TEXT("dez")
		};
		return FString::Printf(TEXT("%d %s %d"), Date.GetDay(), Months[Date.GetMonth() - 1], Date.GetYear());
	}
}
