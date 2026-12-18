#pragma once
class CRole;class CNpc;
namespace cqyh::brother {bool Together(CRole*);void Award(CRole*,int);void TeamAward(CRole*,int);bool Same(CRole*,CRole*);bool CreditWine(CRole*,CRole*);int Total(CRole*);int Members(CRole*);bool Command(CRole*,CNpc*,int,int&);}
