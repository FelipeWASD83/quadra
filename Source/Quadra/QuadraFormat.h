#pragma once

#include "CoreMinimal.h"

namespace QuadraFormat
{
	/** 70000 -> "70.000" (separador brasileiro). */
	FString Integer(int64 Value);
	/** "$ 70.000", "-$ 1.200". */
	FString Money(int64 Value, const FString& Currency);
	/** "1 jan 2031". */
	FString Date(const FDateTime& Date);
}
