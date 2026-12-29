"""Editor Data Validation for the Deep's painted surfaces."""
import unreal as ue


# Scalar and vector parameters set by Halls.cpp and Descent.cpp.
PARAMETERS = {
    '/Game/M_Deep.M_Deep': (('Heat', 'Sleep', 'Front', 'Blaze'), ('Ember',)),
    '/Game/M_DeepWorks.M_DeepWorks': (('Heat', 'Stage', 'Drop', 'Rim'), ('Ember',)),
    '/Game/M_DeepCard.M_DeepCard': (('Paint',), ('Glow',)),
}


def mesh_error(mesh):
    # Halls.cpp overrides only slot 0, even when a prop changes mesh.
    slots = mesh.get_editor_property('static_materials')
    if len(slots) != 1:
        names = [str(slot.material_slot_name) for slot in slots]
        return (f'needs only material slot 0, found {len(slots)} {names}. '
                'Assign all faces to slot 0 in Blender, remove extra slots, re-export and reimport')
    # M_DeepCard uses uniform paint and glow, without the packed UVs.
    if mesh.get_path_name() != '/Game/Deep/DeepCard.DeepCard':
        count = mesh.get_num_tex_coords(0)
        if count < 4:
            return (f'needs UV0–3 on LOD 0, found {count} channels. Restore Finish, Glow, Ember and Order '
                    'in deepset/studio.py, re-export and reimport')


def material_error(material):
    scalars, vectors = PARAMETERS[material.get_path_name()]
    library = ue.MaterialEditingLibrary
    missing = []
    for kind, required, names in (
            ('scalar', scalars, library.get_scalar_parameter_names(material)),
            ('vector', vectors, library.get_vector_parameter_names(material))):
        available = {str(name).lower() for name in names}
        missing.extend(f'{kind} {name}' for name in required if name.lower() not in available)
    if missing:
        return f"is missing {', '.join(missing)}. Restore these parameters in deep_surface.py and rebuild Materials"


def texture_error(texture):
    grain = isinstance(texture, ue.Texture2DArray)
    compression = ue.TextureCompressionSettings.TC_BC7 if grain else ue.TextureCompressionSettings.TC_MASKS
    fixes = []
    if texture.get_editor_property('srgb'):
        fixes.append('disable sRGB')
    if texture.get_editor_property('compression_settings') != compression:
        fixes.append('set compression to BC7' if grain else 'set compression to Masks')
    if grain and texture.get_editor_property('mip_gen_settings') != ue.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE:
        fixes.append('set mip generation to SimpleAverage')
    if fixes:
        script = 'import_surfaces.py' if grain else 'material.py'
        return f"stores linear data. In {script}, {', '.join(fixes)} and reimport"


@ue.uclass()
class QuestSceneryValidator(ue.EditorValidatorBase):
    @ue.ufunction(override=True)
    def can_validate_asset(self, asset):
        path = asset.get_path_name()
        return ((isinstance(asset, ue.StaticMesh) and path.rsplit('/', 1)[0] == '/Game/Deep')
                or (isinstance(asset, ue.Material) and path in PARAMETERS)
                or (isinstance(asset, ue.Texture2D) and path == '/Game/T_Fieldwork.T_Fieldwork')
                or (isinstance(asset, ue.Texture2DArray) and path == '/Game/T_Grain.T_Grain'))

    @ue.ufunction(override=True)
    def validate_loaded_asset(self, asset):
        if isinstance(asset, ue.StaticMesh):
            error = mesh_error(asset)
        elif isinstance(asset, ue.Material):
            error = material_error(asset)
        else:
            error = texture_error(asset)
        if error:
            self.asset_fails(asset, f'{asset.get_path_name()} {error}')
            return ue.DataValidationResult.INVALID
        self.asset_passes(asset)
        return ue.DataValidationResult.VALID
