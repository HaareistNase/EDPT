// Linear diffuse medians from matching DXR hit IDs and the V147 G-buffer.
// Normalize the neutral BC7 swatches while retaining their surface variation.
void calibrate152(inout Mat m){
 uint i=m.rid;
 if(i>=20 && i<=22)m.diffuse*=25./(255.*.637);
 if(i==24)m.diffuse*=16./(255.*.357);
 if(i==25)m.diffuse*=9./(255.*.210);
 if(i==27)m.diffuse*=float3(44,44,41)/(255.*.210);
 if(i==29)m.diffuse*=float3(33,31,24)/(255.*.210);
 if(i==31)m.diffuse*=float3(87,37,13)/(255.*.637);
}
