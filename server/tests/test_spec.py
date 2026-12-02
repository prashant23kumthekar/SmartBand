from smartband_ota.spec import error_envelope, load_spec


def test_spec_has_fourteen_errors():
    spec = load_spec()
    assert spec["hw_id"] == "NRF52840-PM-A"
    assert len(spec["errors"]) == 14


def test_error_envelope():
    body = error_envelope("E-006", "bad signature", "abc")
    assert body["id"] == 6
    assert body["retry"] is False
    assert body["request_id"] == "abc"
