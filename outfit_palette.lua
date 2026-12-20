-- Curated color families. Each tuple is [main, companion, accent, neutral].
-- Skin is selected separately: any palette works with any skin color.
local M={}
M.themes={
 {'Clássico','364B63','A9BEC9','E1D6C3','25313E','547488'},
 {'Marinho','263D60','8DA9BD','D8B668','202B3E','556E9A'},
 {'Terra','8E5139','CBA67C','EAE0C8','493A32','835D3F'},
 {'Bosque','435F49','AAB495','DDBF93','343E39','66806C'},
 {'Outono','A45842','CF9D61','E9D5B1','594044','906548'},
 {'Lavanda','A397C4','D6B9D2','EEE4E8','554969','8072A8'},
 {'Rosé','A65F76','E6BBC1','F4E5DB','56434C','AD718A'},
 {'Sorvete','8FBDB1','D8CACB','F3E1B5','527B75','58978D'},
 {'Céu','7298BD','B9CFE1','F4E6D0','3F5672','638BA8'},
 {'Vinho','74384D','BC8A98','E6C9AE','3F2935','986173'},
 {'Café','695247','BCA28D','F0E3CF','41342E','976D50'},
 {'Grafite','43464C','A3A6AD','E6D9BC','292A30','746B88'},
 {'Dourado','B88842','DAC6A3','F7E9D1','65533D','C29456'},
 {'Oceano','36747E','8EBFC3','E4D8BE','2A4854','488994'},
 {'Jardim','826D95','B7C3A1','E9DCC3','4D455B','8976A0'},
 {'Pop','B45A55','E8AC87','FAE3B3','53495B','BA7373'},
}
local naturalHair={
 warm={'211C1B','4B3228','68452F','865536','A86B42','A34F32','C49B65','E0C394'},
 cool={'211C1B','302522','4B3228','68452F','A88E71','D7CFC2','777476'},
 neutral={'211C1B','302522','4B3228','68452F','865536','C49B65','D7CFC2'}
}
-- Temperature belongs to the outfit, never to skin. Natural and fantasy hair
-- both use a tone curated for the chosen color family.
local temperature={'neutral','cool','warm','neutral','warm','cool','cool','cool','cool','neutral','warm','neutral','warm','cool','neutral','warm'}
local naturalEyes={'3D2C24','5F4632','93693B','677950','4F7C83','6E88A6','62666F','887665'}
local function pick(list,rng) return list[rng(#list)] end
local function darker(c)
 return string.format('%02X%02X%02X',math.floor(tonumber(c:sub(1,2),16)*.72+.5),math.floor(tonumber(c:sub(3,4),16)*.72+.5),math.floor(tonumber(c:sub(5,6),16)*.72+.5))
end
local last={}
function M.apply(colors,rng,mode)
 local i=rng(#M.themes)
 if last[mode]==i then i=i%#M.themes+1 end
 last[mode]=i
 local t=M.themes[i];local main,comp,accent,dark,fantasy=t[2],t[3],t[4],t[5],t[6]
 local a,b=main,comp
 if rng(2)==2 then a,b=b,a end
 local hair=rng(4)==1 and fantasy or pick(naturalHair[temperature[i]],rng)
 local iris=rng(3)==1 and fantasy or pick(naturalEyes,rng)
 colors.hair=hair;colors.brow=darker(hair);colors.iris=iris;colors.irisRight=rng(3)==1 and fantasy or pick(naturalEyes,rng)
 colors.primary=a;colors.secondary=b;colors.third=accent
 colors.upperPrimary=a;colors.upperSecondary=b;colors.upperThird=accent
 colors.lowerPrimary=dark;colors.lowerSecondary=b;colors.lowerThird=accent
 colors.shoePrimary=dark;colors.shoeSecondary=a;colors.shoeThird=accent;colors.shoeDetail=b
 colors.hairExtra=b;colors.hairExtra2=accent;colors.accessory=accent;colors.clothWhite='F5F2EB'
 return t[1],i
end
return M
