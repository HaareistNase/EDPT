// Approximate single-scattering environment BRDF. The light field has
// no incident direction. The ground term uses a rough reflection cone.
float3 envResponse(float3 f0,float roughness,float nv){
 float r=saturate(roughness);
 float3 F=saturate(f0);
 float grazing=1-saturate(nv);
 float g2=grazing*grazing;
 F+=(max(1-r,F)-F)*(g2*g2*grazing);
 return F*(1-.5*r*r);
}
float groundCoverage(float reflectedDown,float roughness){
 // Marginal of the isotropic GGX slope distribution across a planar
 // horizon. Reflection doubles a small tilt. Broaden continuously at grazing.
 float width=max(.002,2*saturate(roughness)*saturate(roughness));
 return saturate(.5+.5*reflectedDown*rsqrt(reflectedDown*reflectedDown+width*width));
}
