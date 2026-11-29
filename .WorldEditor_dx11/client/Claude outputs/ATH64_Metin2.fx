// ATH64 / Metin2 DX11 client texture packer (see ATH64_Metin2.xml).
// mesh_vtf_ps.hlsl (GR2_VEGETATION): orm.r = AO, orm.g = roughness, orm.b = metallic,
// height .r (grey) for relief + vegetation VS displacement.
void TexturePacking(STexturePackingInput sInput, inout STexturePackingOutput sOutput)
{
    // color + opacity (Modeler works in linear space -> store sRGB like every DDS of the client)
    sOutput.m_vTexture0 = float4(LinearTosRgb(sInput.m_vColor), sInput.m_fOpacity);

    // normal, as the Modeler stores it (same as the "Standard" packer)
    sOutput.m_vTexture1.rgb = sInput.m_vNormal;

    // AO / roughness (= 1 - gloss) / metallic
    sOutput.m_vTexture2.rgb = float3(sInput.m_fAmbientOcclusion, 1.0 - sInput.m_fGloss, sInput.m_fMetallic);

    // height: only .r -> written as a single-channel grey texture
    sOutput.m_vTexture3.r = sInput.m_fHeight;
}
