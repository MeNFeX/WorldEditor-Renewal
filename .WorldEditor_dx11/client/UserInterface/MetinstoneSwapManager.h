#pragma once

#include <vector>
#include <unordered_map>
#include "../EterBase/Singleton.h"
#include "../eterLib/TextFileLoader.h"

/*
* @author: blackdragonx61 / Mali
* @date: 04.04.2023
* @github: https://github.com/blackdragonx61
* @dev: https://metin2.dev/profile/14335-mali
* @youtube: https://www.youtube.com/blackdragonx61
*/

namespace MetinstoneSwap
{
	using RangeVnumVec = std::vector<DWORD>;

	struct SwapInfo
	{
		const RangeVnumVec* range_vnums;
		DWORD swap_vnum;
		bool use_color;
	};

	using SwapVec = std::vector<SwapInfo>;

	class Manager : public singleton<Manager>
	{
	public:
		Manager();
		virtual ~Manager();

		bool Load(const char* file_name);
		BYTE GetEventFlag() const;
		void SetEventFlag(BYTE flag);
		const SwapInfo* GetSwapDataByVnum(DWORD vnum) const;

	private:
		bool __LoadRange(CTextFileLoader& text_file_loader);
		bool __LoadSwap(CTextFileLoader& text_file_loader);
		void __Refresh();
		bool __IsInRangeVec(DWORD vnum) const;

	private:
		BYTE event_flag_;
		const SwapVec* current_swap_vec_;
		std::unordered_map<BYTE, RangeVnumVec> range_map_;
		std::unordered_map<BYTE, SwapVec> swap_map_;
	};
}
