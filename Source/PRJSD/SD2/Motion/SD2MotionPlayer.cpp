// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MotionData.h"

namespace
{
	/** joint table @0x80080E98: {type, bone, depth, nExtra} */
	const uint8 JointTable[21][4] =
	{
		{ 0, 0, 1, 0 }, { 0, 1, 2, 0 }, { 0, 2, 3, 0 }, { 6, 3, 4, 0 }, { 7, 4, 5, 0 },
		{ 6, 5, 4, 0 }, { 9, 6, 5, 1 }, { 10, 8, 6, 3 }, { 6, 11, 7, 0 },
		{ 6, 12, 4, 0 }, { 9, 13, 5, 1 }, { 10, 15, 6, 3 }, { 6, 18, 7, 0 },
		{ 9, 19, 2, 1 }, { 11, 21, 3, 1 }, { 6, 23, 4, 0 }, { 2, 24, 5, 0 },
		{ 9, 25, 2, 1 }, { 11, 27, 3, 1 }, { 6, 29, 4, 0 }, { 2, 30, 5, 0 },
	};

	/** bit-packed key layout (39-byte keys): {bits, bias} per value */
	const int8 BitPack[46][2] =
	{
		{ 8, 0 }, { 7, -64 }, { 8, 0 }, { 6, -32 }, { 6, -24 }, { 6, 96 }, { 6, -32 }, { 6, -24 }, { 6, -32 }, { 5, -16 },
		{ 5, -16 }, { 7, -64 }, { 6, -40 }, { 6, -32 }, { 6, -32 }, { 5, 40 }, { 8, 0 }, { 7, -64 }, { 8, 0 }, { 7, -64 },
		{ 7, 0 }, { 7, -64 }, { 7, -66 }, { 6, -32 }, { 5, -72 }, { 8, 0 }, { 7, -64 }, { 8, 0 }, { 7, -64 }, { 7, 0 },
		{ 7, -64 }, { 7, -62 }, { 8, 0 }, { 7, -48 }, { 8, 0 }, { 7, -120 }, { 7, -64 }, { 6, -32 }, { 7, -64 }, { 8, 0 },
		{ 7, -48 }, { 8, 0 }, { 7, -120 }, { 7, -64 }, { 6, -32 }, { 7, -64 },
	};

	int32 KeyBytesOf(int32 Type)
	{
		switch (Type)
		{
		case 0: case 9: case 7: return 3;
		case 3: case 6: case 10: return 2;
		default: return 1;
		}
	}

	FORCEINLINE void SC(int32 A, int32& S, int32& C)
	{
		SD2::SinCos(A, S, C);
	}

	FORCEINLINE int32 Clamp16(int32 V)
	{
		return FMath::Clamp(V, -32768, 32767);
	}

	int32 Wrap12(int32 V)
	{
		V = (V + 0x1000) & 0xFFF;
		return V > 0x7FF ? V - 0x1000 : V;
	}

	FSD2Mat3 MMul(const FSD2Mat3& A, const FSD2Mat3& B)
	{
		FSD2Mat3 O;
		for (int32 R = 0; R < 3; ++R)
		{
			for (int32 Cc = 0; Cc < 3; ++Cc)
			{
				const int64 V = ((int64)A.M[3 * R] * B.M[Cc] + (int64)A.M[3 * R + 1] * B.M[3 + Cc] + (int64)A.M[3 * R + 2] * B.M[6 + Cc]) >> 12;
				O.M[3 * R + Cc] = Clamp16((int32)V);
			}
		}
		return O;
	}

	FSD2Mat3 Transpose(const FSD2Mat3& A)
	{
		FSD2Mat3 O;
		for (int32 R = 0; R < 3; ++R)
		{
			for (int32 Cc = 0; Cc < 3; ++Cc)
			{
				O.M[3 * R + Cc] = A.M[3 * Cc + R];
			}
		}
		return O;
	}

	/** GTE MVMVA sf=1 with IR clamp */
	void MV(const FSD2Mat3& M, const int32 In[3], int32 Out[3])
	{
		int32 T[3];
		for (int32 R = 0; R < 3; ++R)
		{
			T[R] = Clamp16((int32)(((int64)M.M[3 * R] * In[0] + (int64)M.M[3 * R + 1] * In[1] + (int64)M.M[3 * R + 2] * In[2]) >> 12));
		}
		Out[0] = T[0]; Out[1] = T[1]; Out[2] = T[2];
	}

	FSD2Mat3 RotEuler3(int32 P0, int32 P1, int32 P2)
	{
		int32 S0, C0, S1, C1, S2, C2;
		SC(P1, S1, C1); SC(P2, S2, C2); SC(P0, S0, C0);
		const int32 I9 = C2 * S1 >> 12;
		const int32 I10 = S2 * S1 >> 12;
		FSD2Mat3 P;
		P.M[6] = -S1; P.M[0] = C2 * C1 >> 12; P.M[3] = S2 * C1 >> 12; P.M[7] = C1 * S0 >> 12; P.M[8] = C1 * C0 >> 12;
		P.M[1] = (I9 * S0 >> 12) - (S2 * C0 >> 12);
		P.M[4] = (C2 * C0 >> 12) + (I10 * S0 >> 12);
		P.M[2] = (S2 * S0 >> 12) + (I9 * C0 >> 12);
		P.M[5] = (I10 * C0 >> 12) - (C2 * S0 >> 12);
		return P;
	}

	/** the same turn as the head's joint makes it (FUN_800238F8): each sum is cut once, not each product */
	FSD2Mat3 RotHead(int32 P0, int32 P1, int32 P2)
	{
		int32 S0, C0, S1, C1, S2, C2;
		SC(P1, S1, C1); SC(P2, S2, C2); SC(P0, S0, C0);
		const int32 I9 = C2 * S1 >> 12;
		const int32 I10 = S2 * S1 >> 12;
		FSD2Mat3 P;
		P.M[6] = -S1; P.M[0] = C2 * C1 >> 12; P.M[3] = S2 * C1 >> 12; P.M[7] = C1 * S0 >> 12; P.M[8] = C1 * C0 >> 12;
		P.M[1] = (I9 * S0 - S2 * C0) >> 12;
		P.M[4] = (C2 * C0 + I10 * S0) >> 12;
		P.M[2] = (S2 * S0 + I9 * C0) >> 12;
		P.M[5] = (I10 * C0 - C2 * S0) >> 12;
		return P;
	}

	FSD2Mat3 RotEulerB(int32 P0, int32 P1, int32 P2)
	{
		int32 S0, C0, S1, C1, S2, C2;
		SC(P0, S0, C0); SC(P1, S1, C1); SC(P2, S2, C2);
		const int32 I3 = S0 * C1 >> 12;
		const int32 I10 = C0 * C1 >> 12;
		FSD2Mat3 D;
		D.M[0] = C1; D.M[3] = S0 * S1 >> 12; D.M[6] = -(C0 * S1 >> 12);
		D.M[1] = S1 * S2 >> 12; D.M[2] = S1 * C2 >> 12;
		D.M[4] = (C0 * C2 >> 12) - (I3 * S2 >> 12);
		D.M[7] = (S0 * C2 >> 12) + (I10 * S2 >> 12);
		D.M[5] = -(I3 * C2 >> 12) - (C0 * S2 >> 12);
		D.M[8] = (I10 * C2 >> 12) - (S0 * S2 >> 12);
		return D;
	}

	/** builds the transpose of the given rows (the game's 4-stride matrices are column-major here) */
	FSD2Mat3 FromRowsT(int32 R0a, int32 R0b, int32 R0c, int32 R1a, int32 R1b, int32 R1c, int32 R2a, int32 R2b, int32 R2c)
	{
		FSD2Mat3 O;
		O.M[0] = R0a; O.M[1] = R1a; O.M[2] = R2a;
		O.M[3] = R0b; O.M[4] = R1b; O.M[5] = R2b;
		O.M[6] = R0c; O.M[7] = R1c; O.M[8] = R2c;
		return O;
	}

	FSD2Mat3 Rot1(int32 A)                       // FUN_8006623C
	{
		int32 S, C; SC(A, S, C);
		return FromRowsT(C, 0, -S, 0, 4096, 0, S, 0, C);
	}

	FSD2Mat3 Rot2A(int32 A, int32 B)             // FUN_80066448 (types 3, 10)
	{
		int32 Sa, Ca, Sb, Cb; SC(A, Sa, Ca); SC(B, Sb, Cb);
		return FromRowsT(Cb, 0, -Sb, Sb * Sa >> 12, Ca, Cb * Sa >> 12, Sb * Ca >> 12, -Sa, Cb * Ca >> 12);
	}

	FSD2Mat3 Rot2B(int32 A, int32 B)             // FUN_800665B8 (type 6)
	{
		int32 Sa, Ca, Sb, Cb; SC(A, Sa, Ca); SC(B, Sb, Cb);
		return FromRowsT(Cb * Ca >> 12, Sb * Ca >> 12, -Sa, -Sb, Cb, 0, Cb * Sa >> 12, Sb * Sa >> 12, Ca);
	}

	FSD2Mat3 RX(int32 A)                          // FUN_80023AB0
	{
		int32 S, C; SC(A, S, C);
		FSD2Mat3 O; O.M[0] = 4096; O.M[1] = 0; O.M[2] = 0; O.M[3] = 0; O.M[4] = C; O.M[5] = -S; O.M[6] = 0; O.M[7] = S; O.M[8] = C;
		return O;
	}

	FSD2Mat3 RY(int32 A)                          // FUN_80023B18
	{
		int32 S, C; SC(A, S, C);
		FSD2Mat3 O; O.M[0] = C; O.M[1] = 0; O.M[2] = S; O.M[3] = 0; O.M[4] = 4096; O.M[5] = 0; O.M[6] = -S; O.M[7] = 0; O.M[8] = C;
		return O;
	}

	/** FUN_800237EC / FUN_8001FB9C: integer angle extraction, optionally relative to target P */
	void DecompGame(const FSD2Mat3& C, const FSD2Mat3* P, int32 Out[3], bool bHalfTurn = false)
	{
		const int32 Ax[3] = { 0x2000, 0, 0 };
		const int32 Bz[3] = { 0, 0, -0x2000 };
		int32 Va[3], Vb[3];
		MV(C, Ax, Va);
		MV(C, Bz, Vb);
		if (P)
		{
			const FSD2Mat3 Pt = Transpose(*P);
			MV(Pt, Va, Va);
			MV(Pt, Vb, Vb);
		}
		int32 A0, A1;
		if (Va[1] == 0 && Va[2] == 0)
		{
			A0 = 0;
			A1 = bHalfTurn && Va[0] <= 0 ? 0x800 : 0;
			if (A1 != 0)
			{
				MV(RY(-A1), Vb, Vb);
			}
		}
		else
		{
			A0 = FSD2Locomotion::RAtan2(Va[1], -Va[2]);
			const FSD2Mat3 M = RX(-A0);
			MV(M, Va, Va);
			MV(M, Vb, Vb);
			A1 = FSD2Locomotion::RAtan2(-Va[2], Va[0]);
			MV(RY(-A1), Vb, Vb);
		}
		Out[0] = A0;
		Out[1] = A1;
		Out[2] = FSD2Locomotion::RAtan2(Vb[1], -Vb[2]);
	}

	void UnpackBits(const uint8* Src, int32 SrcLen, uint8 Out[46])
	{
		int32 Pos = 0;
		for (int32 i = 0; i < 46; ++i)
		{
			const int32 Bits = BitPack[i][0];
			const int32 Bias = BitPack[i][1];
			const int32 Byte = Pos >> 3;
			int32 W = Byte < SrcLen ? Src[Byte] : 0;
			if (Byte + 1 < SrcLen)
			{
				W |= Src[Byte + 1] << 8;
			}
			const int32 V = ((W >> (Pos & 7)) & ((1 << Bits) - 1)) + Bias;
			Out[i] = (uint8)(V & 0xFF);
			Pos += Bits;
		}
	}

	int16 ReadS16(const uint8* P) { return (int16)(P[0] | (P[1] << 8)); }
	uint32 ReadU32(const uint8* P) { return (uint32)P[0] | ((uint32)P[1] << 8) | ((uint32)P[2] << 16) | ((uint32)P[3] << 24); }

	int32 Parents[32];
	bool bParentsBuilt = false;

	void BuildParents()
	{
		if (bParentsBuilt)
		{
			return;
		}
		for (int32 i = 0; i < 32; ++i)
		{
			Parents[i] = -1;
		}
		for (int32 j = 0; j < 21; ++j)
		{
			int32 P = -1;
			for (int32 k = 0; k < j; ++k)
			{
				if (JointTable[k][2] == JointTable[j][2] - 1)
				{
					P = JointTable[k][1];
				}
			}
			for (int32 e = 0; e <= JointTable[j][3]; ++e)
			{
				Parents[JointTable[j][1] + e] = P;
			}
		}
		bParentsBuilt = true;
	}
}

// ------------------------------------------------------------------------------------------ packs

bool FSD2MotionPack::Parse(TArray<uint8>&& InBytes)
{
	Data = MoveTemp(InBytes);
	Entries.Reset();
	AnchorKeys.Reset();
	if (Data.Num() < 4)
	{
		return false;
	}
	const int64 Count = ReadU32(Data.GetData());
	if (4 + 8 * Count > Data.Num())
	{
		return false;
	}
	const int32 N = (int32)Count;
	Base = 4 + 8 * N;
	Entries.Reserve(N);
	for (int32 i = 0; i < N; ++i)
	{
		const uint32 Word = ReadU32(&Data[4 + 8 * i]);
		const uint32 Key = Word & 0x3FFFFFFF;
		const uint32 Info = ReadU32(&Data[8 + 8 * i]);
		Entries.Add(Key, TPair<int32, int32>((int32)(Info >> 20), (int32)(Info & 0xFFFFF)));
		if (Word & 0x80000000u)
		{
			AnchorKeys.Add(Key);
		}
	}
	return true;
}

bool FSD2MotionPack::Find(uint32 Key, int32& OutFrames, int32& OutOffset) const
{
	if (const TPair<int32, int32>* E = Entries.Find(Key))
	{
		OutFrames = E->Key;
		OutOffset = E->Value;
		return true;
	}
	return false;
}

FSD2MotionLibrary& FSD2MotionLibrary::Get()
{
	static FSD2MotionLibrary Library;
	return Library;
}

bool FSD2MotionLibrary::EnsureLoaded()
{
	if (bLoaded && Revision == USD2DataAsset::GetRevision())
	{
		return Packs.Num() > 0;
	}
	// the banks of the game data (DA_SD2_Motions), in the game's search order; a pack that did not change is kept
	const USD2MotionBanks* Banks = USD2GameData::GetMotions();
	bLoaded = true;
	Revision = USD2DataAsset::GetRevision();
	auto Load = [](const TArray<TObjectPtr<USD2MotionPack>>& From, TArray<FSD2MotionPack>& To)
	{
		TArray<FSD2MotionPack> Old = MoveTemp(To);
		To.Reset();
		for (const USD2MotionPack* Asset : From)
		{
			if (!Asset)
			{
				continue;
			}
			FSD2MotionPack* Same = Old.FindByPredicate([Asset](const FSD2MotionPack& P) { return P.Data.Num() > 0 && P.Data == Asset->Bytes; });
			FSD2MotionPack Pack;
			if (Same)
			{
				To.Add(MoveTemp(*Same));
			}
			else if (Pack.Parse(TArray<uint8>(Asset->Bytes)))
			{
				To.Add(MoveTemp(Pack));
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("SD2: %s is not a motion pack"), *Asset->GetName());
			}
		}
	};
	Load(Banks ? Banks->Match : TArray<TObjectPtr<USD2MotionPack>>(), Packs);
	Load(Banks ? Banks->Entrance : TArray<TObjectPtr<USD2MotionPack>>(), EntrancePacks);
	return Packs.Num() > 0;
}

bool FSD2MotionLibrary::SetStory(const USD2MotionPack* Asset)
{
	if (!Asset || (StoryPacks.Num() == 1 && StoryPacks[0].Data == Asset->Bytes))
	{
		return Asset != nullptr;
	}
	StoryPacks.Reset();
	FSD2MotionPack Pack;
	if (!Pack.Parse(TArray<uint8>(Asset->Bytes)))
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s is not a motion pack"), *Asset->GetName());
		return false;
	}
	StoryPacks.Add(MoveTemp(Pack));
	return true;
}

bool FSD2MotionLibrary::FindPack(uint32 Key, const FSD2MotionPack*& OutPack, int32& OutFrames, int32& OutOffset) const
{
	for (const FSD2MotionPack& Pack : InBank())
	{
		if (Pack.Find(Key, OutFrames, OutOffset))
		{
			OutPack = &Pack;
			return true;
		}
	}
	return false;
}

int32 FSD2MotionLibrary::NumFrames(int32 Id, int32 Var, int32 Sel) const
{
	const FSD2MotionPack* Pack = nullptr;
	int32 Frames = 0, Offset = 0;
	return FindPack(MakeKey(Id, Var, Sel), Pack, Frames, Offset) ? Frames : 0;
}

bool FSD2MotionLibrary::IsAnchorTrack(int32 Id, int32 Var, int32 Sel) const
{
	const uint32 Key = MakeKey(Id, Var, Sel);
	for (const FSD2MotionPack& Pack : InBank())
	{
		if (Pack.Entries.Contains(Key))
		{
			return Pack.AnchorKeys.Contains(Key);
		}
	}
	return false;
}

void FSD2MotionLibrary::ForEachTrack(TFunctionRef<void(int32 Id, int32 Var, int32 Sel)> Visit) const
{
	TSet<uint32> Seen;
	for (const FSD2MotionPack& Pack : InBank())
	{
		TArray<uint32> Keys;
		Pack.Entries.GetKeys(Keys);
		Keys.Sort();
		for (const uint32 Key : Keys)
		{
			bool bAlready = false;
			Seen.Add(Key, &bAlready);
			if (!bAlready)
			{
				Visit((int32)(Key >> 16), (int32)((Key >> 8) & 0xFF), (int32)(Key & 0xFF));
			}
		}
	}
}

int32 FSD2MotionLibrary::NumVariants(int32 Id, int32 Sel) const
{
	int32 N = 0;
	while (N < 256 && Exists(Id, N, Sel))
	{
		++N;
	}
	return N;
}

const uint8* FSD2MotionLibrary::GetFrame(int32 Id, int32 Var, int32 Sel, int32 Frame, int32& OutLength) const
{
	OutLength = 0;
	const FSD2MotionPack* Pack = nullptr;
	int32 Frames = 0, Offset = 0;
	if (!FindPack(MakeKey(Id, Var, Sel), Pack, Frames, Offset) || Frame < 0 || Frame >= Frames)
	{
		return nullptr;
	}

	const uint8* D = Pack->Data.GetData();
	const int32 Size = Pack->Data.Num();
	int32 P = Pack->Base + Offset;
	int32 F = 0;
	while (F <= Frame && P < Size)
	{
		const uint8 B = D[P];
		if ((B & 0x80) == 0)
		{
			F += B;
			++P;
		}
		else
		{
			const int32 Len = B & 0x7F;
			if (F == Frame)
			{
				OutLength = FMath::Min(Len, Size - P - 1);
				return D + P + 1;
			}
			P += Len + 1;
			++F;
		}
	}
	return nullptr;
}

// ------------------------------------------------------------------------------------------ joints

FSD2Mat3 FSD2Joint::KeyTurn(const uint8* Key)
{
	return RotEuler3(Key[0] << 4, Key[1] << 4, Key[2] << 4);
}

void FSD2Joint::Split(const FSD2Mat3& From, const FSD2Mat3& To, int32 OutBlend[3], bool bHalfTurn)
{
	// E(a, b, c - a) = To^T * From
	int32 D[3];
	DecompGame(From, &To, D, bHalfTurn);
	int32 Twist = D[2] + D[0];
	if (Twist > 0x7FF) Twist -= 0x1000;
	if (Twist < -0x7FF) Twist += 0x1000;
	OutBlend[0] = D[0]; OutBlend[1] = D[1]; OutBlend[2] = Twist;
}

FSD2Mat3 FSD2Joint::OnTheWay(const FSD2Mat3& To, const int32 Blend[3], int32 Rest)
{
	return MMul(To, RotEulerB(Blend[0], Blend[1] * Rest >> 12, (Blend[2] * Rest >> 12) - Blend[0]));
}

int32 FSD2Joint::KeyBytes() const
{
	return KeyBytesOf(Type);
}

int32 FSD2Joint::Feed(const uint8* Key, int32 InN)
{
	N = InN;
	K = 0;
	if (Type == 0 || Type == 9)
	{
		P = KeyTurn(Key);
		Split(C, P, Blend);
	}
	else
	{
		const int32 M = KeyBytes();
		for (int32 i = 0; i < M; ++i)
		{
			const int32 V = Key[i] << 4;
			Start[i] = Cur[i];
			Tgt[i] = V;
			if (Start[i] < V)
			{
				if (V - Start[i] > 0x800) Start[i] += 0x1000;
			}
			else if (Start[i] - V > 0x800)
			{
				Start[i] -= 0x1000;
			}
		}
	}
	return KeyBytes();
}

void FSD2Joint::Step(FSD2Mat3* Out)
{
	const bool bSwing = Type == 0 || Type == 9;
	if (K < N)
	{
		++K;
		const int32 T = (K << 12) / N;
		if (bSwing)
		{
			C = OnTheWay(P, Blend, 0x1000 - T);
		}
		else
		{
			for (int32 i = 0; i < KeyBytes(); ++i)
			{
				Cur[i] = Start[i] + ((Tgt[i] - Start[i]) * T >> 12);
			}
		}
	}
	else if (bSwing)
	{
		C = P;
	}
	else
	{
		for (int32 i = 0; i < KeyBytes(); ++i)
		{
			Cur[i] = Tgt[i];
		}
	}

	switch (Type)
	{
	case 0:
		Out[0] = C;
		break;
	case 9:
	{
		Out[0] = C;
		int32 A[3];
		DecompGame(C, nullptr, A);
		const int32 U = Wrap12(A[2] + A[0]);
		Out[1] = RotEulerB(A[0], Wrap12(A[1]) >> 1, (U >> 1) - A[0]);       // FUN_8001EC88 half twist
		break;
	}
	case 7:
		Out[0] = RotHead(Cur[0], Cur[1], Cur[2]);
		break;
	case 2:
		Out[0] = Rot1(Cur[0]);
		break;
	case 11:
		Out[0] = Rot1(Cur[0]);
		Out[1] = Rot1(Wrap12(Cur[0]) >> 1);
		break;
	case 6:
		Out[0] = Rot2B(Cur[0], Cur[1]);
		break;
	default:
	{
		Out[0] = Rot2A(Cur[0], Cur[1]);
		if (Type == 10)
		{
			const int32 Ua = Wrap12(Cur[0]), Ub = Wrap12(Cur[1]);
			Out[1] = Rot2A(Ua >> 2, Ub >> 1);
			Out[2] = Rot2A(Ua >> 1, Ub);
		}
		break;
	}
	}
}

// ------------------------------------------------------------------------------------------ pose

FSD2MotionPose::FSD2MotionPose()
{
	BuildParents();
	Joints.SetNum(21);
	for (int32 j = 0; j < 21; ++j)
	{
		FSD2Joint& J = Joints[j];
		J.Type = JointTable[j][0];
		J.Bone = JointTable[j][1];
		J.Depth = JointTable[j][2];
		J.NumExtra = JointTable[j][3];
		if (J.Type == 0 || J.Type == 9)
		{
			J.P = RotEuler3(0, 0, 0);
			J.C = J.P;
		}
	}
	for (FSD2Mat3& L : Locals)
	{
		L = FSD2Mat3();
	}
}

int32 FSD2MotionPose::ParentOf(int32 Bone)
{
	BuildParents();
	return Bone >= 0 && Bone < 32 ? Parents[Bone] : -1;
}

void FSD2MotionPose::SetRoot(const FIntVector& Target, int32 InN)
{
	// (a key that cuts the last one short starts from where THAT one started, not from where the pelvis is: only a key that has arrived
	// writes the start, FUN_80020CF0)
	const int32 PrevTargetY = RootTarget.Y;
	RootTarget = Target;
	RootMode = bAnchorTrack ? 1 : 0;                                // FUN_80020548 / FUN_80020608
	if (bIgnoreRootY)
	{
		// +0x114 bit 2 (0x294's 0x40000000, the flights): the key's height is not written - the target keeps its own
		// (the game's root offset: the tumble / flight adds its fall to it)...
		RootTarget.Y = PrevTargetY;
	}
	if (!bRootYUnscaled)
	{
		// ...and FUN_800204B4 then scales whatever target height there is by the body scale (+0x114 bit 1 clear): with
		// bit 2 set every fed root key scales the root offset once more (recomp exp_fall_e/f: The Rock's 4118 turns the
		// tumble's -2544 into -2558 at 0x294's first key, -2572 at its second)
		RootTarget.Y = (RootTarget.Y * BodyScale) >> 12;
	}
	if (RootScale != 0)
	{
		RootTarget.X = (RootTarget.X * RootScale) >> 12;           // FUN_800204B4
		RootTarget.Z = (RootTarget.Z * RootScale) >> 12;
	}
	if (bMirror)
	{
		RootTarget.X = -RootTarget.X;                               // FUN_80020548 / FUN_80020608: +0x3C bit 8
	}
	RootN = InN;
	RootK = 0;
}

int32 FSD2MotionPose::FeedJoint(int32 Joint, const uint8* Key, int32 InN)
{
	if (!bMirror)
	{
		return Joints[Joint].Feed(Key, InN);
	}
	// FUN_800206f4 (wrestler joint table): the key goes to the other side's joint (same type) with its sideways angles
	// negated (signed bytes); the hips turn about the vertical by 180 - a2
	static const uint8 Other[21] = { 0, 1, 2, 3, 4, 9, 10, 11, 12, 5, 6, 7, 8, 17, 18, 19, 20, 13, 14, 15, 16 };
	static const uint8 Ops[21] = { 1 | 8, 1 | 4, 1 | 4, 2, 1 | 4, 2, 1 | 4, 1, 2, 2, 1 | 4, 1, 2, 1 | 4, 0, 2, 0, 1 | 4, 0, 2, 0 };
	FSD2Joint& J = Joints[Other[Joint]];
	uint8 K[3] = { 0, 0, 0 };
	const int32 Bytes = J.KeyBytes();
	for (int32 i = 0; i < Bytes; ++i)
	{
		K[i] = Key[i];
	}
	const uint8 Op = Ops[Joint];
	if (Op & 1) K[0] = (uint8)(-(int8)K[0]);
	if (Op & 2) K[1] = (uint8)(-(int8)K[1]);
	if (Op & 4) K[2] = (uint8)(-(int8)K[2]);
	if (Op & 8) K[2] = (uint8)(-0x80 - (int8)K[2]);
	return J.Feed(K, InN);
}

void FSD2MotionPose::FeedAll(const uint8* Vals, int32 InN)
{
	int32 P = 0;
	for (int32 j = 0; j < Joints.Num(); ++j)
	{
		P += FeedJoint(j, Vals + P, InN);
	}
}

void FSD2MotionPose::Apply(const uint8* Chunk, int32 L)
{
	int32 P = 0;
	while (P < L)
	{
		const uint8 B = Chunk[P];
		if (B == 0x78)
		{
			return;
		}
		if (B == 0x7D)
		{
			P += 8;
			continue;
		}
		if (B == 0x7E)
		{
			if (P + 8 > L) return;
			SetRoot(FIntVector(ReadS16(Chunk + P + 2), ReadS16(Chunk + P + 4), ReadS16(Chunk + P + 6)), Chunk[P + 1] + 1);
			P += 8;
			continue;
		}
		if (B == 0x7C)
		{
			// one joint alone: a key of one, two or three bytes, whatever its type takes
			if (P + 3 > L || Chunk[P + 1] >= Joints.Num() || P + 3 + Joints[Chunk[P + 1]].KeyBytes() > L) return;
			P += 3 + FeedJoint(Chunk[P + 1], Chunk + P + 3, Chunk[P + 2] + 1);
			continue;
		}
		if (B == 0x7B)
		{
			if (P + 11 > L) return;
			const int32 N = Chunk[P + 1] + 1;
			SetRoot(FIntVector(ReadS16(Chunk + P + 2), ReadS16(Chunk + P + 4), ReadS16(Chunk + P + 6)), N);
			P += 8;
			P += FeedJoint(0, Chunk + P, N);
			continue;
		}
		if ((B >> 4) == 6)
		{
			if (P + 4 > L) return;
			const uint32 Mask = Chunk[P + 1] | (Chunk[P + 2] << 8) | (Chunk[P + 3] << 16);
			const int32 N = ((B & 0xF) | ((Chunk[P + 3] >> 1) & 0x30)) + 1;
			int32 Q = P + 4;
			if (Chunk[P + 3] & 0x80)
			{
				SetRoot(FIntVector(ReadS16(Chunk + Q), ReadS16(Chunk + Q + 2), ReadS16(Chunk + Q + 4)), N);
				Q += 6;
			}
			for (int32 i = 0; i < Joints.Num(); ++i)
			{
				if (Mask & (1u << i))
				{
					if (Q + Joints[i].KeyBytes() > L) return;
					Q += FeedJoint(i, Chunk + Q, N);
				}
			}
			P = Q;
			continue;
		}

		const int32 N = (B & 0xF) + 1;
		int32 Q = P + 1;
		if (B & 0x60)
		{
			if ((B & 0x20) == 0)
			{
				SetRoot(FIntVector(ReadS16(Chunk + Q), ReadS16(Chunk + Q + 2), ReadS16(Chunk + Q + 4)), N);
				Q += 6;
			}
			else
			{
				const uint32 V = ReadU32(Chunk + Q);
				const int32 X = ((int32)(V << 22)) >> 22;
				const int32 Y = -(int32)((V >> 10) & 0x7FF);
				const int32 Z = ((int32)V) >> 21;
				SetRoot(FIntVector(X, Y, Z - 300), N);
				Q += 4;
			}
		}
		uint8 Vals[46];
		if ((B & 0x10) == 0)
		{
			if (Q + 46 > L) return;
			FMemory::Memcpy(Vals, Chunk + Q, 46);
			Q += 46;
		}
		else
		{
			UnpackBits(Chunk + Q, FMath::Max(0, L - Q), Vals);
			Q += 39;
		}
		FeedAll(Vals, N);
		P = Q;
	}
}

void FSD2MotionPose::Step()
{
	if (RootMode == 1)
	{
		// FUN_80020CF0 mode 1: each frame of the key moves the anchor by a quarter of its x/z (the root offset
		// stays put); the height interpolates over N + 1 frames
		if (RootK <= RootN)
		{
			AnchorStepX += RootTarget.X;
			AnchorStepZ += RootTarget.Z;
			++RootK;
			if (RootK < RootN)
			{
				Root.Y = RootStart.Y + ((RootTarget.Y - RootStart.Y) * (((RootK + 1) << 12) / (RootN + 1)) >> 12);
			}
			else
			{
				Root.Y = RootStart.Y = RootTarget.Y;
			}
		}
	}
	else if (++RootK < RootN)
	{
		const int32 T = (RootK << 12) / RootN;
		Root.X = RootStart.X + ((RootTarget.X - RootStart.X) * T >> 12);
		Root.Y = RootStart.Y + ((RootTarget.Y - RootStart.Y) * T >> 12);
		Root.Z = RootStart.Z + ((RootTarget.Z - RootStart.Z) * T >> 12);
	}
	else
	{
		RootStart = Root = RootTarget;
		RootK = RootN + 1;
	}

	for (FSD2Joint& J : Joints)
	{
		FSD2Mat3 Out[4];
		J.Step(Out);
		for (int32 e = 0; e <= J.NumExtra; ++e)
		{
			Locals[J.Bone + e] = Out[e];
		}
	}
}

void FSD2MotionPose::CommitRootXZ()
{
	Root.X = Root.Z = 0;
	RootStart.X = RootStart.Z = 0;
	RootTarget.X = RootTarget.Z = 0;
}

void FSD2MotionPose::RotateRootY(int32 Angle)
{
	const FSD2Mat3 M = RY(Angle);
	FSD2Joint& J = Joints[0];
	J.C = MMul(M, J.C);
	J.P = MMul(M, J.P);
	Locals[J.Bone] = MMul(M, Locals[J.Bone]);
}

void FSD2MotionPose::SnapFedKeys()
{
	for (FSD2Joint& J : Joints)
	{
		if (J.K != 0)
		{
			continue;                                            // not keyed this frame: it keeps its course
		}
		if (J.Type == 0 || J.Type == 9)
		{
			J.C = J.P;                                           // no swing-twist left to blend from the old pose
			J.Blend[0] = J.Blend[1] = J.Blend[2] = 0;
		}
		else
		{
			for (int32 i = 0; i < 3; ++i)
			{
				J.Start[i] = J.Cur[i] = J.Tgt[i];
			}
		}
	}
	if (RootK == 0)
	{
		if (RootMode == 1)
		{
			RootStart.Y = Root.Y = RootTarget.Y;                 // anchor track: x / z stay per-frame anchor steps
		}
		else
		{
			RootStart = Root = RootTarget;
		}
	}
}

void FSD2MotionPose::ShiftRootY(int32 DY)
{
	Root.Y += DY;
	RootStart.Y += DY;
	RootTarget.Y += DY;
}

FVector FSD2MotionPose::MulPoint(const FSD2Mat3& R, const FVector& T, const FIntVector& P)
{
	// the GTE's rotate and translate: whole numbers, each sum cut at the 12th bit
	auto Row = [&](int32 r, double At)
	{
		return (double)(int16)(FMath::FloorToInt32(At) + (int32)(((int64)R.M[3 * r] * P.X + (int64)R.M[3 * r + 1] * P.Y + (int64)R.M[3 * r + 2] * P.Z) >> 12));
	};
	return FVector(Row(0, T.X), Row(1, T.Y), Row(2, T.Z));
}

FSD2Mat3 FSD2MotionPose::Scaled(const FSD2Mat3& R, int32 Scale)
{
	FSD2Mat3 O;
	for (int32 i = 0; i < 9; ++i)
	{
		O.M[i] = (int32)(int16)((R.M[i] * Scale) >> 12);
	}
	return O;
}

int32 ISD2MotionEvents::EventLength(uint8 Op)
{
	switch (Op)
	{
	case 0x01: case 0x06: case 0x09: case 0x17: case 0x1B: case 0x1C: case 0x26: case 0x30: case 0x50: case 0x51: case 0x54:
	case 0x57: case 0x5A: case 0x5B: case 0x5C: case 0xB0:
		return 2;
	case 0x03: case 0x0A: case 0x0D: case 0x21: case 0x25: case 0x31: case 0x53:
		return 3;
	case 0x02: case 0x14: case 0x15: case 0x18: case 0x1E: case 0x27: case 0x32:
		return 4;
	case 0x19: case 0x1F: case 0x33: case 0x55:
		return 5;
	case 0x13: case 0x1A: case 0x52:
		return 6;
	case 0x4F:
		return 8;
	default:
		return 1;
	}
}

FSD2Mat3 FSD2MotionPose::Mul(const FSD2Mat3& A, const FSD2Mat3& B)
{
	return MMul(A, B);
}

FSD2Mat3 FSD2MotionPose::Transposed(const FSD2Mat3& R)
{
	return Transpose(R);
}

FIntVector FSD2MotionPose::MulDir(const FSD2Mat3& R, const FIntVector& V)
{
	const int32 In[3] = { V.X, V.Y, V.Z };
	int32 O[3];
	MV(R, In, O);
	return FIntVector(O[0], O[1], O[2]);
}

FSD2Mat3 FSD2MotionPose::TurnZYX(const FIntVector& Angles)
{
	return RotEuler3(Angles.X, Angles.Y, Angles.Z);
}

void FSD2MotionPose::SetJoint(int32 Joint, const FSD2Mat3& R)
{
	FSD2Joint& J = Joints[Joint];
	J.P = J.C = R;
	J.Blend[0] = J.Blend[1] = J.Blend[2] = 0;
	J.N = J.K = 0;
	Locals[J.Bone] = R;
}

void FSD2MotionPose::OneBone(const FSD2Mat3& BaseR, const FVector& BaseT, FSD2Mat3& OutR, FVector& OutT) const
{
	OutT = MulPoint(BaseR, BaseT, Root);
	OutR = MMul(BaseR, Locals[Joints[0].Bone]);
}

void FSD2MotionPose::WorldBones(const TArray<FIntVector>& Offsets, const FIntVector& Base, int32 Facing, FSD2Mat3* OutR, FVector* OutT) const
{
	// FUN_8003BDC0 / FUN_80020CF0: the anchor's matrix, then bone by bone down the chain, all in whole numbers. The pelvis stands at the
	// root offset; the body scale goes into its matrix (FUN_800252F4) and with that into every bone after it
	FSD2Mat3 StackR[16];
	FVector StackT[16];
	StackR[0] = RY(Facing);
	StackT[0] = FVector(Base);
	for (const FSD2Joint& J : Joints)
	{
		const FSD2Mat3& PR = StackR[J.Depth - 1];
		const FVector T = MulPoint(PR, StackT[J.Depth - 1], J.Bone == 0 ? FIntVector(Root.X, Root.Y, Root.Z)
			: Offsets.IsValidIndex(J.Bone) ? Offsets[J.Bone] : FIntVector::ZeroValue);
		for (int32 e = 0; e <= J.NumExtra; ++e)
		{
			FSD2Mat3 R = MMul(PR, Locals[J.Bone + e]);
			if (J.Bone == 0)
			{
				R = Scaled(R, BodyScale);
			}
			OutR[J.Bone + e] = R;
			OutT[J.Bone + e] = T;
			StackR[J.Depth + e] = R;
			StackT[J.Depth + e] = T;
		}
	}

	// (a mirrored motion needs nothing here: its keys were decoded onto the opposite side's joints, FUN_800206f4)
}

// ------------------------------------------------------------------------------------------ runner

void FSD2MotionRunner::Start(int32 InId, int32 InVar, int32 InSel, int32 StartFrame)
{
	PrevId = Id;
	Id = InId;
	Var = InVar;
	Sel = InSel;
	Frame = StartFrame;
	Ticks = 0;
}

bool FSD2MotionRunner::IsPastEnd() const
{
	return Frame >= FSD2MotionLibrary::Get().NumFrames(Id, Var, Sel);
}

void FSD2MotionRunner::Tick(ISD2MotionEvents* Events)
{
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	if (Id >= 0)
	{
		for (int32 Guard = 0; Guard < 32; ++Guard)
		{
			++Ticks;
			if (Frame >= Lib.NumFrames(Id, Var, Sel))
			{
				break;                                   // past the end: hold the pose
			}
			int32 Len = 0;
			const uint8* Chunk = Lib.GetFrame(Id, Var, Sel, Frame, Len);
			++Frame;
			if (!Chunk || Len <= 0)
			{
				break;                                   // empty frame
			}
			int32 P = 0;
			if (Chunk[0] & 0x80)
			{
				const int32 RecLen = FMath::Min((Chunk[0] + 1) & 0x7F, Len);
				if (Events && !Events->HandleMotionEvents(Chunk + 1, RecLen - 1))
				{
					continue;                            // motion changed: fetch again this frame
				}
				P = RecLen;
			}
			if (P < Len)
			{
				Pose.bAnchorTrack = Lib.IsAnchorTrack(Id, Var, Sel);    // FUN_8003BC24: S+0x42 per fetched frame
				Pose.Apply(Chunk + P, Len - P);
			}
			break;
		}
	}
	if (Pose.bSnapNextKeys)
	{
		Pose.bSnapNextKeys = false;
		Pose.SnapFedKeys();                                      // a camera cut: the first keys are shown as they are
	}
	Pose.Step();
}
