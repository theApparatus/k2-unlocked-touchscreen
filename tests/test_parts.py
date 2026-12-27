"""Named parts: what is shown must match what the printer reports."""
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'backend'))
import parts
import test_display_telemetry


def fans(travel=352.5):
    tach = {'tachometer_pin': 'PA1'}
    return {
        'stepper_x': {'position_max': travel}, 'fan': tach, 'heater_fan heatbreak_fan': tach,
        'controller_fan extruder_motor_fan': {}, 'fan_generic auxiliary_fan': {},
        'temperature_fan chamber_exhaust_fans': {}, 'controller_fan ssr_board_fan': {},
        'chamber_heater_circulation_fan chamber_heater_fan': tach,
        'extruder': {}, 'heater_bed': {}, 'heater_generic chamber_heater': {},
        'filament_switch_sensor filament_sensor': {},
        'fan_feedback': {'fan_objects': 'heater_fan heatbreak_fan, fan',
                         'fan_names': 'heatbreak fan, part cooling fan'}}


READY = {'webhooks': {'state': 'ready'}}


class Catalog(unittest.TestCase):
    def spots(self, travel):
        return {part['id']: part['spots'] for part in parts.catalog(fans(travel))}

    def test_places_follow_the_model(self):
        plus, pro = self.spots(352.5), self.spots(302)
        self.assertEqual([len(plus['side_fan']), len(pro['side_fan'])], [2, 1])
        self.assertNotEqual(plus['exhaust_fan'], pro['exhaust_fan'])

    def test_an_unconfirmed_place_is_never_marked(self):
        for travel in (352.5, 302):
            self.assertEqual(self.spots(travel)['electronics_fan'], [])
        self.assertTrue(all(not spots for spots in self.spots(260).values()))
        for part in parts.catalog(fans(260)):
            self.assertEqual(part['where'], '')

    def test_the_chamber_sensor_is_just_right_of_the_chute(self):
        for travel in (352.5, 302):
            spots = self.spots(travel)
            (_, _, top), (_, right, bottom) = spots['chute']
            (surface, across, down), = spots['chamber_sensor']
            with self.subTest(travel=travel):
                self.assertEqual(surface, 'back')
                self.assertTrue(right < across < right + .1)
                self.assertTrue(top < down < bottom)

    def test_head_fans_are_on_different_sides(self):
        for travel in (352.5, 302):
            spots = self.spots(travel)
            self.assertEqual([spots[name][0][1] for name in
                              ('part_fan', 'heatbreak_fan', 'extruder_fan')],
                             ['back', 'left', 'right'])

    def test_every_spot_is_on_a_known_surface(self):
        for travel in (352.5, 302):
            for part, spots in self.spots(travel).items():
                for surface, *position in spots:
                    with self.subTest(part=part):
                        self.assertIn(surface, ('back', 'left', 'right', 'head', 'bed'))
                        if surface == 'head':
                            self.assertIn(position.pop(0), ('left', 'right', 'back', 'front'))
                        self.assertEqual(len(position), 0 if surface == 'bed' else 2)
                        self.assertTrue(all(0 <= value <= 1 for value in position))

    def test_only_configured_fans_and_real_tachometers(self):
        settings = fans()
        del settings['fan_generic auxiliary_fan']
        found = {part['id']: part for part in parts.catalog(settings)}
        self.assertNotIn('side_fan', found)
        self.assertEqual({name for name, part in found.items() if part.get('measured')},
                         {'part_fan', 'heatbreak_fan', 'chamber_heater_fan'})
        self.assertEqual(found['extruder_fan']['alerts'], [])
        self.assertIn('fan_feedback: STALL on heatbreak fan for ', found['heatbreak_fan']['alerts'])
        self.assertEqual(parts.catalog({}), [])


class States(unittest.TestCase):
    def state(self, name, values=None, connected=True, webhooks=None, **status):
        objects = {part['id']: part['object'] for part in parts.PARTS}
        if values is not None:
            status[objects[name]] = values
        return parts.states(fans(), {**(webhooks or READY), **status}, connected)[name]

    def test_on_and_off(self):
        self.assertEqual(self.state('side_fan', {'speed': .25, 'rpm': None}),
                         {'state': 'on', 'percent': 25})
        self.assertEqual(self.state('part_fan', {'speed': .5, 'rpm': 5000.}),
                         {'state': 'on', 'percent': 50, 'turning': True})
        # Heater fans are off while cold. That is not a fault.
        self.assertEqual(self.state('heatbreak_fan', {'speed': 0., 'rpm': 0.}),
                         {'state': 'off', 'percent': 0})

    def test_zero_reading_alone_is_not_a_failure(self):
        self.assertEqual(self.state('part_fan', {'speed': 1., 'rpm': 0.}),
                         {'state': 'on', 'percent': 100, 'turning': False})

    def test_failure_is_the_drivers_verdict_and_survives_its_shutdown(self):
        stopped = {'webhooks': {'state': 'shutdown'}}
        for webhooks in (READY, stopped):
            self.assertEqual(self.state('part_fan', {'speed': 1., 'rpm': 0.}, webhooks=webhooks,
                                        fan_feedback={'stalled': ['fan']}), {'state': 'failed'})

    def test_unknown_without_fresh_readings(self):
        unknown = {'state': 'unknown'}
        running = {'speed': 1., 'rpm': 5000.}
        self.assertEqual(self.state('part_fan'), unknown)
        self.assertEqual(self.state('part_fan', {'rpm': 0.}), unknown)
        self.assertEqual(self.state('part_fan', running, connected=False), unknown)
        self.assertEqual(self.state('part_fan', running,
                                    webhooks={'webhooks': {'state': 'shutdown'}}), unknown)


    def test_sensor_readings(self):
        for name, values, words in (
                ('nozzle_sensor', {'temperature': 214.6}, '215 °C'),
                ('chamber_sensor', {'temperature': 31}, '31 °C'),
                ('filament_sensor', {'filament_detected': True}, 'Detected'),
                ('filament_sensor', {'filament_detected': False}, 'Not detected')):
            self.assertEqual(self.state(name, values), {'state': 'reading', 'words': words})
            self.assertEqual(self.state(name, values, connected=False), {'state': 'unknown'})
        for name in ('nozzle_sensor', 'filament_sensor'):
            self.assertEqual(self.state(name, {}), {'state': 'unknown'})


class Subscription(unittest.TestCase):
    setUp = test_display_telemetry.DisplayTelemetry.setUp

    def test_fan_readings_are_read_only_while_the_page_is_open(self):
        before = self.s.subscription_objects()
        self.assertNotIn('fan_feedback', before)
        self.s.settings = fans()
        self.s.submit({'action': 'view', 'page': 'parts'})
        opened = self.s.subscription_objects()
        self.assertEqual(opened['fan'], ['speed', 'rpm'])
        # The Fans page still needs its own field from the shared object.
        self.assertIn('manual_speed', opened['temperature_fan chamber_exhaust_fans'])
        # Objects shared with the other pages keep every field they had.
        self.assertIn('target', opened['extruder'])
        name = 'filament_switch_sensor filament_sensor'
        self.assertEqual(opened[name], before[name])
        # No tachometer reading has arrived yet.
        self.assertNotEqual(self.s.snapshot()['part_states']['part_fan'].get('turning'), True)
        self.s.stream_message({'id': 2, 'result': {'eventtime': 100, 'status': {
            'webhooks': {'state': 'ready'}, 'fan': {'speed': .5, 'rpm': 4000.}}}})
        self.assertTrue(self.s.snapshot()['part_states']['part_fan']['turning'])
        self.s.submit({'action': 'view', 'page': 'home'})
        self.assertEqual(self.s.subscription_objects(), before)
        self.assertEqual(self.s.status['fan'], {'speed': .5})
        self.assertEqual(self.s.snapshot()['part_states'], {})


if __name__ == '__main__':
    unittest.main()
