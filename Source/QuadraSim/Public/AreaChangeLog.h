#pragma once

#include "CoreMinimal.h"

/**
 * Registro de "o que mudou e onde", com versão. A simulação marca a área de
 * cada mudança; quem desenha guarda a última versão que viu e refaz só o que
 * mudou. Se o histórico não alcança mais, refaz tudo.
 */
struct FAreaChangeLog
{
	static constexpr int32 MaxHistory = 4096;

	void Mark(const FBox2D& Area)
	{
		++Version;
		Changes.Add({ Version, Area });
		if (Changes.Num() > MaxHistory)
		{
			Changes.RemoveAt(0, MaxHistory / 4);
		}
	}

	/** Esquece o histórico: quem tiver versão antiga refaz tudo. */
	void Reset()
	{
		++Version;
		Changes.Reset();
	}

	int64 GetVersion() const { return Version; }

	bool GetChangesSince(int64 SinceVersion, TArray<FBox2D>& OutAreas) const
	{
		OutAreas.Reset();
		if (SinceVersion >= Version)
		{
			return true;
		}
		if (Changes.Num() == 0 || Changes[0].Version > SinceVersion + 1)
		{
			return false;
		}
		for (const FEntry& Change : Changes)
		{
			if (Change.Version > SinceVersion)
			{
				OutAreas.Add(Change.Area);
			}
		}
		return true;
	}

private:
	struct FEntry
	{
		int64 Version = 0;
		FBox2D Area = FBox2D(ForceInit);
	};

	int64 Version = 0;
	TArray<FEntry> Changes;
};
