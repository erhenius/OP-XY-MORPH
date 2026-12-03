#include "morph_project.cpp"
namespace probe {
bool owns(opxy::u32 t,opxy::u32 i){return journals[t].owns(i);}
bool any(opxy::u32 t){return journals[t].any();}
}
