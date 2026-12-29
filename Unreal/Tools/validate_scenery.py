"""Editor Data Validation rule for the static meshes imported by import_scenery."""
import unreal as ue


@ue.uclass()
class QuestSceneryValidator(ue.EditorValidatorBase):
    @ue.ufunction(override=True)
    def can_validate_asset(self, asset):
        return isinstance(asset, ue.StaticMesh) and asset.get_path_name().rsplit('/', 1)[0] == '/Game/Deep'

    @ue.ufunction(override=True)
    def validate_loaded_asset(self, asset):
        # Halls.cpp overrides only slot 0, even when a prop changes mesh.
        slots = asset.get_editor_property('static_materials')
        if len(slots) != 1:
            names = [str(slot.material_slot_name) for slot in slots]
            self.asset_fails(asset, f'{asset.get_path_name()} needs only material slot 0, found {len(slots)} {names}. '
                                    'Assign all faces to slot 0 in Blender, remove extra slots, re-export and reimport')
            return ue.DataValidationResult.INVALID
        self.asset_passes(asset)
        return ue.DataValidationResult.VALID
