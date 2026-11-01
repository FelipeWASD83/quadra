#include "History.h"

void FCityHistory::Add(const FHistorySample& Sample)
{
	if (Samples.Num() > 0 && Samples.Last().Year == Sample.Year && Samples.Last().Month == Sample.Month)
	{
		Samples.Last() = Sample;
		return;
	}
	Samples.Add(Sample);
	if (Samples.Num() > MaxSamples)
	{
		Samples.RemoveAt(0, Samples.Num() - MaxSamples);
	}
}

void FCityHistory::SerializeSave(FArchive& Ar)
{
	Ar << Samples;
	if (Ar.IsLoading() && Samples.Num() > MaxSamples)
	{
		Samples.RemoveAt(0, Samples.Num() - MaxSamples);
	}
}
