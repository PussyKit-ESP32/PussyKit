#pragma once
namespace PussySnatcher {
inline const char* text(unsigned index){static const char* const lines[]={
"Oh honey, you call THAT a portal?","Pussy was here. You're welcome.","Nice try, bad kitty!","Something smells phishy, darling.","Too cute to be fooled. MEOW!",
"BAD KITTY! HANDS OFF MY DATA!","HISS! You've annoyed the Pussy.","Claws out. Game over.","Not today, you phishy little furball!","Pussy bites back. HISS!",
"Silent paws, loud secrets.","Psst... Pussy sees everything.","A little pawprint, a big surprise.","You never saw this kitty coming.","Shhh... the cat is watching.",
"MEOW.exe HAS ENTERED THE CHAT!","404: GOOD KITTY NOT FOUND!","PURR PURR BOOM! TOTAL CAT CHAOS!","YOUR PORTAL SMELLS LIKE FISH!","TOO MANY PAWS! NOT ENOUGH BRAINS!"};return lines[index%20];}
}
